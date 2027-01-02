"""Check four strikes for every wardrobe and three guard heights in Unreal.

The isolated fittings start from one recorded encounter. Armory.json remains
suitable for a regular review. ArmoryAudit.json adds presentation-only reach
tests. No inventory, character state, save, or game clock is used.
Use --figure to check either hero. Run record.py first, then this after building QuestEditor.
"""
from dataclasses import dataclass
from pathlib import Path
from copy import deepcopy
from itertools import combinations
import argparse
import json
import math
import os
import re
import subprocess

import host

ROOT = Path(__file__).resolve().parents[1]
TAKES = ROOT / "Saved/ArtReview"
LOGS = ROOT / "Saved/Playtests"
EDITOR = host.EDITOR
MEASUREMENT = re.compile(r"Quest (handle|spear point|hand gap|grip fit|mace gap|edge|support|stance|missed|gesture|offhand) ")
STROKES = ("FirstCut", "ReturnCut", "Crosscut", "Drive")
# The original take uses a low Beetle. Exercise the same rig at middle
# height and at the upper end of Bestiary::GuardHeight's clamped range.
HEIGHTS = {"": None, "Mid": 105, "High": 139}
BLADES = {"Starter", "Dagger", "Sword"}
PLANTED = BLADES | {"Greatsword"}
WARDROBE = {
    "Bare": [],
    "Common": ["Dagger", "Leather Armor", "Cap", "Handwraps", "Shoes", "Pendant", "Loop"],
    "Magic": ["Sword", "Chain Mail", "Coif", "Gloves", "Boots", "Necklace", "Ring"],
    "Rare": ["Axe", "Scale Mail", "Helm", "Mitts", "Greaves", "Talisman", "Circle"],
    "Epic": ["Mace", "Plate Mail", "Crown", "Gauntlets", "Sabatons", "Amulet", "Band"],
    "Legendary": ["Greatsword", "Plate Mail", "Helm", "Gauntlets", "Sabatons", "Amulet", "Ring"],
    "Lancer": ["Spear", "Scale Mail", "Crown", "Gauntlets", "Greaves", "Amulet", "Loop"],
    "God": ["Greatsword", "Asprika", "Helm", "Gauntlets", "Sleipnir", "Amulet", "Megingjord"],
}


def pairs(left, right):
    """zip(strict=True) needs Python 3.10. A short row must still fail, never drop an item."""
    left, right = tuple(left), tuple(right)
    if len(left) != len(right):
        raise ValueError(f"{len(left)} entries against {len(right)}")
    return zip(left, right)


def wardrobe(src, figure="male"):
    """Set up the same item combinations for motion and close camera review."""
    suits = {}
    for outfit, models in WARDROBE.items():
        shot = dict(deepcopy(src), figure=figure)
        for row, item in pairs(shot["equipment"], models or [""] * 7):
            # Outfit labels are independent of the rarity strings sent by Quest.
            if outfit == "Lancer":
                rarity = "Legendary" if item == "Spear" else "Rare"
            elif outfit == "God":
                rarity = "God" if item in {"Asprika", "Sleipnir", "Megingjord"} else "Legendary"
            else:
                rarity = outfit
            row[1:] = [item, item, rarity] if item else ["Empty", "", ""]
        suits["Fit" + outfit] = shot
    return suits


def prepare(figure):
    suits = wardrobe(json.loads((TAKES / "Act.json").read_text())["Scene1_1"], figure)
    (TAKES / "Armory.json").write_text(json.dumps(suits))
    audit = {name + suffix: shot if height is None else dict(shot, studyHeight=height)
             for name, shot in suits.items() for suffix, height in HEIGHTS.items()}
    (TAKES / f"ArmoryAudit_{figure}.json").write_text(json.dumps(audit))


@dataclass
class Pose:
    frame: int
    time: float
    y: float
    z: float
    chest: float
    hips: float
    step: float
    heel: float
    hand: float
    height: float
    wrist: float
    support: float
    tip: tuple
    contact: tuple
    spark: int
    glint: int
    metal: float
    toe: tuple
    shoulder: tuple
    bevel: tuple
    side: tuple
    guard_grip: tuple
    grip: tuple
    missed: float
    guide_missed: float
    stance: tuple


def contacts(move, fits):
    """Report surface intersections separately from the projections along the blade."""
    expected = {(key + suffix, f) for key, parts in WARDROBE.items() if parts and parts[0] == "Greatsword"
                for suffix in HEIGHTS for f in range(10, 47)}
    assert set(fits) == expected, (move, "missing or extra grip measurements", len(fits), len(expected))
    for row in fits.values():
        assert len(row) == 11 and row[0] == 1 and all(math.isfinite(x) for x in row), ("incomplete grip", row)
    gloves, pommel = (min(row[i] for row in fits.values()) for i in (1, 2))
    print(f"{move} in {len(fits)} frames. Minimum axial gaps in cm, gloves {gloves:.2f}, rear glove to pommel {pommel:.2f}")
    labels = ("between gloves", "rear glove to pommel", "rear cuff to pommel", "front cuff to pommel",
              "front glove to rear cuff", "rear glove to front cuff", "front glove off cuff", "rear glove off cuff")
    problems = []
    for i, label in enumerate(labels, 3):
        # Each hand should join its own cuff. Other pairs should stay clear.
        found = [key for key, row in fits.items() if row[i] != int(i >= 9)]
        if found:
            problems.append(f"{label} in {len(found)} frames, first at {found[0][0]} frame {found[0][1]}")
    assert not problems, (move, problems)


def measurements(lines):
    """Each Unreal log line may carry at most one strike measurement."""
    for line in lines:
        match = MEASUREMENT.search(line)
        if match:
            assert not MEASUREMENT.search(line, match.end()), ("multiple strike measurements", line)
            yield match[1], line[match.end():].split(), line


def rehearse(take, move, port, path, *options):
    cmd = [EDITOR, ROOT / "Quest.uproject", "-game", "-nullrhi", "-unattended",
           "-NoSplash", "-NoSound", "-NoP4", "-stdout", "-FullStdOutLogOutput",
           "-QuestReview", "-QuestStudy", "-QuestForms", f"-QuestTake={take}",
           "-QuestStrikeAudit", f"-QuestStroke={move}", f"-ModelContextProtocolPort={port}", "-ExecCmds=t.MaxFPS 0",
           *options]
    with path.open("w") as stream:
        env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
        subprocess.run(cmd, cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT,
                       check=True, timeout=200)


def record(move, port, reuse, figure, contact=False):
    path = LOGS / f"{STROKES[move]}-{figure}.log"
    if not reuse:
        rehearse(f"ArmoryAudit_{figure}", move, port, path, *(["-QuestGripContact"] if contact else []))

    def add(samples, key, value):
        assert key not in samples, ("duplicate strike measurement", line)
        samples[key] = value

    rows, gaps, joints, edges, hands, short, fits = {}, {}, {}, {}, {}, {}, {}
    tips, grips, stance = {}, {}, {}
    for kind, fields, line in measurements(path.read_text(errors="replace").splitlines()):
        if kind == "handle":
            label, main, second = fields
            diameters = float(main), float(second)
            assert all(math.isfinite(d) for d in diameters), ("nonfinite handle", line)
            add(grips, label[3:], diameters)
        if kind == "spear point":
            label, distance = fields
            add(tips, label[3:], float(distance))
        if kind == "hand gap":
            label, index, *data = fields
            spacing, between, pommel = map(float, data)
            assert all(math.isfinite(v) for v in (spacing, between, pommel)), line
            assert spacing >= 18 and between > 0 and pommel > 0, (path, "check the two gloves and pommel", line)
            add(hands, (label[3:], int(index)), (spacing, between, pommel))
        if contact and kind == "grip fit":
            label, index, *data = fields
            add(fits, (label[3:], int(index)), tuple(map(float, data)))
        if kind == "mace gap":
            label, index, pixels = fields
            width = float(pixels)
            assert math.isfinite(width), ("nonfinite mace gap", line)
            add(gaps.setdefault(label[3:], {}), int(index), width)
        if kind == "edge":
            label, index, *data = fields
            values = tuple(map(float, data))
            assert len(values) == 12 and all(math.isfinite(v) for v in values), line
            add(edges, (label, int(index)), values)
        if kind == "stance":
            label, index, *data = fields
            values = tuple(map(float, data))
            assert len(values) == 12 and all(math.isfinite(v) for v in values), line
            add(stance, (label, int(index)), tuple(values[i:i + 3] for i in range(0, 12, 3)))
        if kind == "support":
            label, index, *data = fields
            values = tuple(map(float, data))
            assert len(values) == 7 and all(math.isfinite(v) for v in values), line
            add(joints, (label, int(index)), values)
        if kind == "missed":
            label, index, *data = fields
            values = tuple(map(float, data))
            assert len(values) == 2 and all(math.isfinite(v) for v in values), line
            add(short, (label, int(index)), values)
        if kind != "gesture":
            continue
        label, index, *values = fields
        n = list(map(float, values))
        assert len(n) == 19 and all(math.isfinite(v) for v in n), line
        samples = rows.setdefault(label[3:], [])
        assert int(index) == len(samples)
        support = joints.pop((label, int(index)))
        edge = edges.pop((label, int(index)))
        samples.append(Pose(int(index), *n[:11], tuple(n[11:14]), tuple(n[14:17]), *map(int, n[17:]),
                            support[0], support[1:4], support[4:7],
                            edge[:3], edge[3:6], edge[6:9], edge[9:12], *short.pop((label, int(index))),
                            stance.pop((label, int(index)), ())))
    assert not stance, ("unmatched stance", path)
    assert not joints and not edges and not short, ("missing gesture", path, len(joints), len(edges), len(short))
    expected = {key + suffix for key in WARDROBE for suffix in HEIGHTS}
    assert set(rows) == expected, (path, rows.keys())
    spears = {name + suffix for name, parts in WARDROBE.items() if parts and parts[0] == "Spear"
              for suffix in HEIGHTS}
    assert set(tips) == spears and all(0 <= d < .01 for d in tips.values()), (
        "Fitted spear misses its traced tip (cm)", tips)
    assert set(grips) == expected, (path, grips)
    two_handed = spears | {name + suffix for name, parts in WARDROBE.items()
                           if parts and parts[0] == "Greatsword" for suffix in HEIGHTS}
    target = 4.98 if figure == "female" else 7.
    for name, (main, second) in grips.items():
        support = 4.788 if figure == "female" and name in spears else target
        assert abs(main - target) <= .01 and (name not in two_handed or abs(second - support) <= .01), (
            "Grip diameter outside the closed hand (cm)", name, main, second)
    expected_hands = {(key + suffix, i) for key, gear in WARDROBE.items() if gear and gear[0] == "Greatsword"
                      for suffix in HEIGHTS for i in range(90)}
    assert set(hands) == expected_hands, (path, "missing greatsword samples")
    expected_legs = {(key + suffix, i) for key, gear in WARDROBE.items()
                     if (gear[0] if gear else "Starter") in PLANTED
                     for suffix in HEIGHTS for i in range(90)}
    assert {(name, p.frame) for name, poses in rows.items() for p in poses if p.stance} == expected_legs, (
        path, "missing or unexpected planted leg samples")
    print(f"{STROKES[move]} minimum spacing, glove gap and pommel gap (cm)",
          *(f"{min(values):.2f}" for values in zip(*hands.values())))
    if contact:
        contacts(STROKES[move], fits)
    return rows, gaps


def spacing(p):
    """Project the distance between the fitted grips onto the blade axis."""
    x, y, z = p.bevel
    a, b, c = p.side
    axis = (y*c - z*b, z*a - x*c, x*b - y*a)
    return sum(d * (g - h) for d, g, h in zip(axis, p.grip, p.guard_grip)) / math.hypot(*axis)


def lost_spear_grips(poses):
    """Radial distance alone also passes a palm behind the main grip."""
    faults = []
    for pose in poses:
        along = -spacing(pose)  # A spear's guide is forward, the greatsword's is behind.
        if not 18 <= along <= 87:
            faults.append((pose.frame, round(along, 2)))
    return faults


MAX_EDGE_DEGREES = 8
MAX_CONTACT_SPREAD_CM = 3


def angle_error(poses, frame, single_edge):
    """Angle between the fitted edge and transverse tip travel, measured in world space."""
    p = poses[frame]
    return cutting_angle(poses[frame - 1].tip, poses[frame + 1].tip, p.bevel, p.side, single_edge)


def cutting_angle(before, after, bevel, side, single_edge):
    travel = [b - a for a, b in pairs(before, after)]
    along, across = (sum(a * b for a, b in pairs(travel, axis)) for axis in (bevel, side))
    # A stationary or purely axial tip would make atan2(0, 0) appear aligned.
    if math.hypot(along, across) < 1:
        return 180.
    error = math.degrees(math.atan2(across, along))
    return abs(error) if single_edge else abs((error + 90) % 180 - 90)


def planted_transfer(swing):
    """Measure each knee against guard, and each planted ankle throughout the action."""
    start = swing[0].stance
    knees = min(max(math.dist(p.stance[i], start[i]) for p in swing) for i in (0, 1))
    slip = max(math.dist(p.stance[i], start[i]) for p in swing for i in (2, 3))
    return knees, slip


def check(takes, verbose):
    def span(seq):
        return max(seq) - min(seq)

    problems, cuts, swipes = [], [], []
    mace = next(k for k, parts in WARDROBE.items() if parts and parts[0] == "Mace")
    gaps = takes["ReturnCut"][1]
    for suffix in HEIGHTS:
        name = mace + suffix
        samples = takes["ReturnCut"][0][name]
        contact = next(p for p in samples if p.spark)
        expected = {p.frame for p in samples if 0 <= p.time <= contact.time}
        assert set(gaps[name]) == expected and expected, ("missing mace draw measurements", name)
        width = min(gaps[name].values())
        if not all(0 < n < 1600 for n in gaps[name].values()):
            problems.append((name, "mace overlaps front boot", width))
        print(f"{name} mace draw clears the forward boot by {width:.1f} px at 1600 × 900")

    for key, parts in WARDROBE.items():
        label = parts[0] if parts else "Starter"
        for suffix in HEIGHTS:
            name = key + suffix
            paths = {}
            motions = {move: rows[name] for move, (rows, _) in takes.items()}
            for move, poses in motions.items():
                assert len(poses) == 90
                contacts = [p for p in poses if p.spark]
                assert contacts and contacts[0].glint, (name, move, "no contact")
                assert sum(p.spark and not prev.spark for prev, p in zip(poses, poses[1:])) == 1
                contact = contacts[0]
                paths[move] = contact
                if label == "Greatsword" and suffix and abs(contact.contact[2] - HEIGHTS[suffix]) > 3:
                    problems.append((name, move, "missed the requested guard height", contact.contact[2]))
                # Check the opening pose through recovery, before the enemy's turn.
                swing = poses[10:47]
                planted = poses[contact.frame - 1:contact.frame + 2]
                drift = max(math.dist((p.step, p.heel), (contact.step, contact.heel)) for p in planted)
                pivot = max(math.dist(p.toe, contact.toe) for p in planted)
                stats = dict(chest=span([p.chest for p in swing]), hips=span([p.hips for p in swing]),
                             shift=span([p.y for p in swing]), height=span([p.z for p in swing]),
                             step=span([p.step for p in swing]), wrist=max(p.wrist for p in swing),
                             support=max(p.support for p in swing), clearance=min(p.tip[2] for p in swing) + 3,
                             metal=min(p.metal for p in swing) + 3, heel=contact.heel + 3,
                             drift=drift, pivot=pivot, missed=max(p.missed for p in planted),
                             guide_missed=max(p.guide_missed for p in swing))
                stats["reach"] = math.dist(contact.shoulder, contact.grip)
                if label == "Greatsword":
                    separation = [spacing(p) for p in swing]
                    stats.update(min_spacing=min(separation), max_spacing=max(separation))
                    # The axes and bone locations in the log are rounded to four places.
                    if min(separation) < 17.99 or max(separation) > 21.01:
                        problems.append((name, move, "rear hand outside winding", min(separation), max(separation)))
                elif label == "Spear":
                    lost = lost_spear_grips(poses)
                    if lost:
                        problems.append((name, move, "lost forward grip (frame, cm)", lost))
                # A mace has radial flanges and a thrust presents the point.
                # The axe hooks even in the fourth slot. The spear sweeps once.
                cutting = (label == "Axe" or label == "Spear" and move == "Crosscut" or
                           label not in ("Mace", "Spear") and move != "Drive")
                if cutting:
                    error = angle_error(poses, contact.frame, label == "Axe")
                    cuts.append(error)
                    stats["edge_degrees"] = error
                    if error > MAX_EDGE_DEGREES:
                        problems.append((name, move, "edge off cutting plane", error))
                    if move == "Crosscut":
                        window = max(angle_error(poses, p.frame, label == "Axe") for p in planted)
                        swipes.append(window)
                        if window > 20 or stats["reach"] < 55:
                            problems.append((name, move, "folded or flat swipe", window, stats["reach"]))
                # For the shared planted strikes, measure both
                # knees and pelvis and reject sliding either ankle.
                motion = ("chest", "shift", "height")
                if label in PLANTED:
                    knees, slip = planted_transfer(swing)
                    stats.update(knees=knees, slip=slip)
                    motion += ("knees",)
                    if slip > .5:
                        problems.append((name, move, "planted ankle slid", slip))
                else:
                    motion += ("hips", "step")
                if verbose:
                    print(name, move, " ".join(f"{k}={v:.2f}" for k, v in stats.items()))
                for k in motion:
                    if stats[k] < 5:
                        problems.append((name, move, "insufficient whole-body movement", k, stats[k]))
                if (stats["wrist"] > .15 or stats["support"] > 1.5 or stats["clearance"] < 0
                        or not 0 <= stats["metal"] < 1000 or abs(stats["heel"]) > 1.5 or
                        max(drift, pivot) > 1.):
                    problems.append((name, move, "lost physical contact", stats))
                # The weapon is drawn wherever the hand got to, so the marks above can't show this.
                if stats["missed"] > 1. or stats["guide_missed"] > 1.5:
                    problems.append((name, move, "hand short of its place", stats["missed"], stats["guide_missed"]))
                if any(p.glint for p in poses if p.time > .6):
                    problems.append((name, move, "lingering trail"))

            farthest, closest = 0., math.inf
            for i, j in combinations(motions, 2):
                a, b = paths[i], paths[j]
                offset = math.dist(a.contact, b.contact)
                change = max(math.dist(x.tip, y.tip) for x, y in zip(motions[i], motions[j]))
                # Distinguish body silhouettes at the instant of contact, not
                # only paths of the tip before or after the damage cue.
                if (abs(a.chest - b.chest) < 5 and abs(a.step - b.step) < 4 and
                        math.dist(a.shoulder, b.shoulder) < 5 and abs(a.z - b.z) < 5):
                    problems.append((name, i, j, "same body pose at contact"))
                if a.time != b.time or offset > MAX_CONTACT_SPREAD_CM or change < 15:
                    problems.append((name, i, j, "gesture mismatch", offset, change))
                farthest, closest = max(farthest, offset), min(closest, change)
            print(f"{name:14} {label:13} hit at {contact.time:.3f}s  "
                  f"{farthest:.2f} cm max contact offset  {closest:.1f} cm least path separation")
    assert not problems, problems
    print(f"{len(cuts)} cutting contacts, {max(cuts):.2f}° worst edge error. "
          f"{len(swipes)} side cuts, {max(swipes):.2f}° worst over three frames.")
    print(f"Passed {len(HEIGHTS) * len(WARDROBE) * len(takes)} fitted motions")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--logs", action="store_true", help="inspect previous captures")
    parser.add_argument("--port", type=int, default=host.free_port())
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--contact", action="store_true", help="check glove, cuff and pommel intersections on greatsword grips")
    parser.add_argument("--figure", choices=("male", "female"), default="male", help="which hero to fit")
    args = parser.parse_args()
    if not args.logs:
        LOGS.mkdir(parents=True, exist_ok=True)
        prepare(args.figure)
    check({name: record(i, args.port, args.logs, args.figure, args.contact) for i, name in enumerate(STROKES)}, args.verbose)

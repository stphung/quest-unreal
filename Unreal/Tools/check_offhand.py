"""Measure both starter hands in ordinary play and in matched 30 Hz thrusts.

Run after ./Unreal/play.sh --build. Live sessions keep their evidence under
Saved/Playtests in separate accounts. Use --live or --controlled for one part.
"""
import argparse
from dataclasses import dataclass
import json
import math
from uuid import uuid4

import check_arms
import check_strikes as strikes
from editor_log import has_presentation_error
import host
from playtest import Game

HEROES = {"female": "Aspen", "male": "Rowan"}
DRIVE = strikes.STROKES.index("Drive")


@dataclass
class Sample:
    frame: int
    stroke: int
    clock: float
    cue: float
    rotation: tuple
    bend: float
    along: float
    radial: float
    intersections: tuple


def read(text, hero, expected, live):
    if has_presentation_error(text):
        raise ValueError(f"{hero} presentation error")
    cases = {key: [] for key in expected}
    for kind, fields, line in strikes.measurements(text.splitlines()):
        if kind != "offhand":
            continue
        name, frame, body, weapon, stroke, *data = fields
        if body != hero or name not in cases:
            raise ValueError(f"Unexpected off-hand sample in {line}")
        if live and weapon != "Starter":
            continue  # Loot may replace the starter midway through the session.
        values = tuple(map(float, data))
        rotation = values[2:6]
        if (weapon != expected[name] or len(values) != 12 or not all(map(math.isfinite, values))
                or abs(math.hypot(*rotation) - 1) > .001 or not 0 <= values[6] <= 180 or values[8] < 0
                or not set(values[9:]) <= {0, 1}):
            raise ValueError(f"Invalid off-hand measurement in {line}")
        cases[name].append(Sample(int(frame), int(stroke), *values[:2], rotation, *values[6:9], values[9:]))
    return cases


def turn(a, b):
    # q and -q are the same orientation.
    dot = sum(x * y for x, y in zip(a.rotation, b.rotation))
    return math.degrees(2 * math.acos(min(1., abs(dot))))


def adjacent(a, b):
    # Do not attribute a long frame or the gap between fights to wrist speed.
    return b.frame == a.frame + 1 and 0 < b.clock - a.clock <= .034


def check(text, hero, expected, live):
    faults = []
    for name, rows in read(text, hero, expected, live).items():
        weapon = expected[name]
        label = f"{hero} live" if live else f"{hero} {name}"
        if live:
            # Require a real swing through recovery, not just a long guard.
            if not any(adjacent(a, b) and adjacent(b, c) and
                       a.stroke == b.stroke == c.stroke and a.stroke >= 0 and
                       0 <= a.cue < .38 and b.cue == .38 and .38 < c.cue < 1.067
                       for a, b, c in zip(rows, rows[1:], rows[2:])):
                raise ValueError(f"{label} missing live contact and recovery")
        else:
            if ([r.frame for r in rows] != list(range(90)) or
                    any(abs(b.clock - a.clock - 1 / 30) > .00002 for a, b in zip(rows, rows[1:]))):
                raise ValueError(f"{label} incomplete thrust")
            if name.endswith(("Cancel", "Miss")):
                reset = 17 if name.endswith("Cancel") else 0
                if reset and (rows[16].stroke != DRIVE or not 0 < rows[16].cue < .38):
                    raise ValueError(f"{label} missing windup before cancellation")
                if any(r.stroke != -1 or r.cue != 100 for r in rows[reset:]):
                    raise ValueError(f"{label} unexpected attack")
            elif rows[23].stroke != DRIVE or rows[23].cue != .38:
                raise ValueError(f"{label} missed the thrust cue")
            rows = rows[:47]  # The opponent gets its own turn afterwards.
        for r in rows:
            for hit, part in zip(r.intersections, ("palm", "cuff", "shoulder")):
                if hit:
                    faults.append(f"{label} frame {r.frame} weapon intersects {part}")
            if weapon == "Greatsword" and not (-21.5 <= r.along <= -17.5 and r.radial <= .5):
                faults.append(f"{label} frame {r.frame} lost rear grip")
            if weapon == "Spear" and not (18 <= r.along <= 87 and r.radial <= 1.5):
                faults.append(f"{label} frame {r.frame} lost forward grip")
            if weapon not in ("Spear", "Greatsword") and math.hypot(r.along, r.radial) <= 22:
                faults.append(f"{label} frame {r.frame} free hand too close to hilt")
        angles = [(turn(a, b), a.frame, b.frame) for a, b in zip(rows, rows[1:]) if adjacent(a, b)]
        peak, start, end = max(angles, key=lambda angle: angle[0])
        if peak > check_arms.LIMITS["wrist"][0]:
            faults.append(f"{label} palm turned {peak:.1f} degrees at frames {start} to {end}")
        if live:
            detail = f", initial bend {rows[0].bend:.1f}, {len(angles)} adjacent pairs"
        else:
            window = " / ".join(f"{turn(rows[i], rows[i + 1]):.1f}" for i in (20, 21, 22))
            detail = f", guard bend {rows[10].bend:.1f}, turns 20-21 / 21-22 / 22-23 = {window}"
        print(f"{label} {len(rows)} samples, peak turn {peak:.1f} degrees at {start} to {end}{detail}")
    if faults:
        raise ValueError("\n".join(faults))


def encounter(figure, hero):
    game = Game("OffHand" + uuid4().hex[:10])
    try:
        game.start(False, ["-QuestOffHandAudit", "-QuestQuality=Smooth"])
        choose = ["key Right"] if figure == "female" else []
        game.send(["type Nia", *choose, "key Enter", "wait 0.4", "key Enter"])
        game.skip_opening()
        log = game.send(["wait 9"]) / "game.log"
    finally:
        game.stop()
    check(log.read_text(errors="replace"), hero, {hero: "Starter"}, live=True)


def controlled(figure, hero, outfits):
    # Both figures face the same opponent, including its diving variant.
    shots = {}
    expected = {}
    for suit, outfit in outfits.items():
        for suffix in ("", "Dive", "Cancel", "Miss"):
            shots[suit + suffix] = dict(outfit, enemy="Grass Mantis")
            expected[suit + suffix] = (strikes.WARDROBE[suit] or ["Starter"])[0]
    strikes.TAKES.mkdir(parents=True, exist_ok=True)
    strikes.LOGS.mkdir(parents=True, exist_ok=True)
    take = f"OffHand_{figure}"
    (strikes.TAKES / f"{take}.json").write_text(json.dumps(shots))
    log = strikes.LOGS / f"{take}.log"
    strikes.rehearse(take, DRIVE, host.free_port(), log, "-QuestMotionAudit", "-QuestOffHandAudit")
    check(log.read_text(errors="replace"), hero, expected, live=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--live", action="store_true")
    mode.add_argument("--controlled", action="store_true")
    args = parser.parse_args()
    faults = []
    if not args.controlled:
        for figure, hero in HEROES.items():
            try:
                encounter(figure, hero)
            except ValueError as error:
                faults.append(str(error))
    if not args.live:
        outfits = check_arms.outfits()
        for figure, hero in HEROES.items():
            try:
                controlled(figure, hero, outfits[figure])
            except ValueError as error:
                faults.append(str(error))
    if faults:
        raise SystemExit("\n".join(faults))


if __name__ == "__main__":
    main()

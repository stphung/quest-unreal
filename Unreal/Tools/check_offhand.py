"""Measure the free hand and both support grips in play and in matched 30 Hz thrusts.

Run after ./Unreal/play.sh --build. Live sessions keep their evidence under
Saved/Playtests in separate accounts. Use --live or --controlled for one part.
Use --support to exercise bare hands across both two-handed weapons and all four attacks.
Use --live --weapon all for every live weapon, or --live --weapon Sword
for just the equipped Sword. The default live session keeps the starter.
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
WEAPONS = ("Starter", "Sword", "Axe", "Mace", "Dagger", "Greatsword", "Spear")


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
    sword_bend: float
    grip_error: float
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
        if live and weapon != expected[name]:
            continue  # An equip or loot change can interrupt the sequence.
        values = tuple(map(float, data))
        rotation = values[2:6]
        if (weapon != expected[name] or int(stroke) not in range(-1, len(strikes.STROKES))
                or len(values) != 14 or not all(map(math.isfinite, values))
                or abs(math.hypot(*rotation) - 1) > .001 or not 0 <= values[6] <= 180 or values[8] < 0
                or (values[9:11] != (-1., -1.) and not (0 <= values[9] <= 180 and values[10] >= 0))
                or not set(values[11:]) <= {0, 1}):
            raise ValueError(f"Invalid off-hand measurement in {line}")
        cases[name].append(Sample(int(frame), int(stroke), *values[:2], rotation, *values[6:11], values[11:]))
    return cases


def turn(a, b):
    # q and -q are the same orientation.
    dot = sum(x * y for x, y in zip(a.rotation, b.rotation))
    return math.degrees(2 * math.acos(min(1., abs(dot))))


def adjacent(a, b):
    # Do not attribute a long frame or the gap between fights to wrist speed.
    return b.frame == a.frame + 1 and 0 < b.clock - a.clock <= .034


def live_drive(rows):
    """Find one uninterrupted Drive, from early windup through the return to guard."""
    start = contact = None
    for i, row in enumerate(rows):
        if (row.stroke != DRIVE or i == 0 or not adjacent(rows[i - 1], row)
                or not 0 <= row.cue - rows[i - 1].cue <= .1):
            start = contact = None
        if row.stroke != DRIVE:
            continue
        if start is None and 0 <= row.cue <= .08:
            start = row.frame
        if start is not None and row.cue == .38 and .28 < rows[i - 1].cue < .38:
            contact = row.frame
        if contact is not None and row.cue >= 1.067 and .9 < rows[i - 1].cue < 1.067:
            return start, contact, row.frame
    return None


def live_gaps(rows, weapon):
    """Use the same evidence requirements while recording and after shutdown."""
    if live_drive(rows) is None:
        yield "continuous Drive windup, contact and recovery"
    # The free palm snapped at .267 to .333 s in a rising cut. Both spear
    # guides reversed while sweeping across the body, before impact.
    if weapon in ("Sword", "Axe", "Mace"):
        stroke, start, end = "ReturnCut", .25, .35
    elif weapon == "Spear":
        stroke, start, end = "Crosscut", .15, .38
    else:
        return
    move = strikes.STROKES.index(stroke)
    active = False
    for i, row in enumerate(rows):
        if (row.stroke != move or i == 0 or not adjacent(rows[i - 1], row)
                or not 0 < row.cue - rows[i - 1].cue <= .034):
            active = False
        if row.stroke == move and 0 <= row.cue <= start:
            active = True
        if active and row.cue >= end:
            return
    yield f"continuous {stroke} from {start} through {end} s"


def check(text, hero, expected, live, move=DRIVE):
    faults = []
    for name, rows in read(text, hero, expected, live).items():
        weapon = expected[name]
        label = f"{hero} live {weapon}" if live else f"{hero} {name}"
        if live:
            # Report collisions or wrist failures even on an interrupted run.
            faults.extend(f"{label} missing {gap}" for gap in live_gaps(rows, weapon))
        else:
            action = "thrust" if move == DRIVE else strikes.STROKES[move]
            if ([r.frame for r in rows] != list(range(90)) or
                    any(abs(b.clock - a.clock - 1 / 30) > .00002 for a, b in zip(rows, rows[1:]))):
                raise ValueError(f"{label} incomplete {action}")
            reset = 17 if name.endswith("Cancel") else 0 if name.endswith("Miss") else len(rows)
            if any(r.stroke != -1 or r.cue != 100 for r in rows[reset:]):
                raise ValueError(f"{label} unexpected attack")
            for r in rows[:reset]:
                cue = 100 if r.frame < 11 else max(0., .38 + (r.frame - 23) / 30)
                if r.stroke != move or abs(r.cue - cue) > .00002:
                    raise ValueError(f"{label} wrong {action} cue at frame {r.frame}")
        # Adjacent-frame turns cannot detect a hand held at an unnatural
        # angle throughout guard. Bare uses the visible mannequin wrist.
        if rows and ((weapon == "Starter" and live) or (not live and name.startswith("Bare"))):
            if any(r.sword_bend < 0 for r in rows):
                faults.append(f"{label} missing visible grip")
            sword = max(rows, key=lambda r: r.sword_bend)
            gap = max(rows, key=lambda r: r.grip_error)
            print(f"{label} peak sword wrist bend {sword.sword_bend:.1f} degrees, hilt offset {gap.grip_error:.2f} cm")
            if sword.sword_bend > 45.:
                faults.append(f"{label} frame {sword.frame} sword wrist bent {sword.sword_bend:.1f} degrees")
            if gap.grip_error > .15:
                faults.append(f"{label} frame {gap.frame} hilt offset {gap.grip_error:.2f} cm")
            worst = max(rows, key=lambda r: r.bend)
            if weapon == "Starter" and worst.bend > 45.:
                faults.append(f"{label} frame {worst.frame} free wrist bent {worst.bend:.1f} degrees")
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
        angles = [(turn(a, b), a, b) for a, b in zip(rows, rows[1:]) if adjacent(a, b)]
        if not angles:
            faults.append(f"{label} no adjacent hand samples")
            continue
        peak, a, b = max(angles, key=lambda angle: angle[0])
        start, end = a.frame, b.frame
        if peak > check_arms.LIMITS["wrist"][0]:
            stroke = strikes.STROKES[b.stroke] if b.stroke >= 0 else "guard"
            faults.append(f"{label} palm turned {peak:.1f} degrees at frames {start} to {end}"
                          f" ({stroke}, {a.cue:.3f} to {b.cue:.3f} s)")
        if live:
            detail = f", initial bend {rows[0].bend:.1f}, {len(angles)} adjacent pairs, Drive frames {live_drive(rows)}"
        else:
            window = " / ".join(f"{turn(rows[i], rows[i + 1]):.1f}" for i in (20, 21, 22))
            detail = f", guard bend {rows[10].bend:.1f}, turns 20-21 / 21-22 / 22-23 = {window}"
        print(f"{label} {len(rows)} samples, peak turn {peak:.1f} degrees at {start} to {end}{detail}")
    if faults:
        raise ValueError("\n".join(faults))


def encounter(figure, hero, weapon):
    game = Game("OffHand" + uuid4().hex[:10])
    try:
        game.start(False, ["-QuestOffHandAudit", "-QuestQuality=Smooth"])
        choose = ["key Right"] if figure == "female" else []
        game.send(["type Nia", *choose, "key Enter", "wait 0.4", "key Enter"])
        game.skip_opening()
        if weapon != "Starter":
            # The debug menu numbers weapon models from one. Let QuestCore
            # generate all fight cues and outcomes on the ordinary road.
            game.send([f"send Debug:Do:gear.slot.0:{WEAPONS.index(weapon)}"])
            equipped = game.frame()["equipment"][0][2]
            if equipped != weapon:
                raise ValueError(f"{hero} expected {weapon}, equipped {equipped}")
        # The starter typically thrusts second. Other grips can leave
        # Drive until the fourth attack in Rowan::Sequence::Next.
        log = game.send(["wait 9" if weapon == "Starter" else "wait 15"]) / "game.log"
        # A defeated opponent can disappear just before contact. Allow two
        # more four-strike phrases in the same log, preserving all failures.
        for _ in range(2):
            text = log.read_text(errors="replace").rpartition("\n")[0]
            rows = read(text, hero, {hero: weapon}, live=True)[hero]
            if not any(live_gaps(rows, weapon)):
                break
            game.send(["wait 7"])
    finally:
        game.stop()
    check(log.read_text(errors="replace"), hero, {hero: weapon}, live=True)


def check_targets(text, outfits):
    """Verify that the opponent actually moved in the paired dive trials."""
    marks = {}
    for line in text.splitlines():
        if "Quest guard mark " not in line:
            continue
        name, frame, *point = line.split("Quest guard mark ", 1)[1].split()
        at = tuple(map(float, point))
        if name in marks or int(frame) != 23 or len(at) != 3 or not all(map(math.isfinite, at)):
            raise ValueError(f"Invalid contact target in {line}")
        marks[name] = at
    if set(marks) != {suit + suffix for suit in outfits for suffix in ("", "Dive")}:
        raise ValueError("Missing or unexpected contact targets")
    for suit in outfits:
        distance = math.dist(marks[suit], marks[suit + "Dive"])
        if distance < .01:
            raise ValueError(f"{suit} dive repeated the stationary target")
        print(f"{suit} guard at contact {marks[suit]}, diving target moved {distance:.2f} cm")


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
    review = {name: shots[name] for name in ("Bare", "Lancer", "Legendary")}
    (strikes.TAKES / f"OffHandReview_{figure}.json").write_text(json.dumps(review))
    log = strikes.LOGS / f"{take}.log"
    strikes.rehearse(take, DRIVE, host.free_port(), log, "-QuestMotionAudit", "-QuestOffHandAudit")
    text = log.read_text(errors="replace")
    check(text, hero, expected, live=False)
    check_targets(text, outfits)


def support(figure, hero, outfits):
    # A live gear swap can put a long weapon in bare hands. The regular
    # outfit fixtures have gloves, which hide the mannequin wrist and cuff.
    bare = outfits["Bare"]
    shots, expected = {}, {}
    for suit in ("Lancer", "Legendary"):
        name = "Bare" + suit
        equipment = [outfits[suit]["equipment"][0], *bare["equipment"][1:]]
        shots[name] = dict(bare, equipment=equipment, enemy="Grass Mantis")
        expected[name] = strikes.WARDROBE[suit][0]
    strikes.TAKES.mkdir(parents=True, exist_ok=True)
    strikes.LOGS.mkdir(parents=True, exist_ok=True)
    for move, action in enumerate(strikes.STROKES):
        take = f"SupportGrip_{figure}_{action}"
        cases, weapons = shots.copy(), expected.copy()
        if move == DRIVE:
            # The serpent can be at either end of its lunge at impact.
            # A stationary mantis never exposed the rear cuff collision.
            for enemy in ("Flower Serpent", "Meadow Serpent"):
                for phase in ("Wind", "Dive"):
                    name = "Bare" + enemy.replace(" ", "") + phase
                    cases[name] = dict(shots["BareLegendary"], enemy=enemy)
                    weapons[name] = "Greatsword"
        (strikes.TAKES / f"{take}.json").write_text(json.dumps(cases))
        log = strikes.LOGS / f"{take}.log"
        strikes.rehearse(take, move, host.free_port(), log, "-QuestMotionAudit", "-QuestOffHandAudit")
        print(hero, action)
        check(log.read_text(errors="replace"), hero, weapons, False, move)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--live", action="store_true")
    mode.add_argument("--controlled", action="store_true")
    mode.add_argument("--support", action="store_true")
    parser.add_argument("--weapon", choices=(*WEAPONS, "all"), help="select a live weapon")
    parser.add_argument("--figure", choices=HEROES, help="check either hero")
    args = parser.parse_args()
    if (args.controlled or args.support) and args.weapon:
        parser.error("--weapon is for live encounters")
    heroes = {args.figure: HEROES[args.figure]} if args.figure else HEROES
    faults = []
    if not args.controlled and not args.support:
        for weapon in (WEAPONS if args.weapon == "all" else (args.weapon or "Starter",)):
            for figure, hero in heroes.items():
                try:
                    encounter(figure, hero, weapon)
                except ValueError as error:
                    faults.append(str(error))
    if not args.live:
        outfits = check_arms.outfits()
        for figure, hero in heroes.items():
            try:
                trial = support if args.support else controlled
                trial(figure, hero, outfits[figure])
            except ValueError as error:
                faults.append(str(error))
    if faults:
        raise SystemExit("\n".join(faults))


if __name__ == "__main__":
    main()

"""Compare boots after fitting on the road and in the separate debug Walk study.

  python3 -B Unreal/Tools/check_travel_support.py
  python3 -B Unreal/Tools/check_travel_support.py --study
  python3 -B Unreal/Tools/check_travel_support.py --study --light

The road needs Trail from record.py --journey and the BossDeath and DungeonDeath
takes from check_travel.py --departures. The study uses disposable heroes with
the same fixed equipment. Add --logs to recheck either set without an editor.
"""

import argparse
import csv
import json
import math
import shutil
import time

import check_travel as travel
import gait
import host
import playtest


HEROES = {"female": "Aspen", "male": "Rowan"}
SIDES = ("Lead", "Rear")
CHANGE = 1076  # Walk study at 30 Hz. The ordinary road has a different clock.
LANES = ("side", "front", "back", "three quarters", "feet", "grade", "start and stop",
         "bend", "behind", "stairs", "weight transfer")


def road_feet(lines, samples, hero, helmets):
    """Keep a heel from inheriting the height of a planted toe and vice versa."""
    feet = {}
    for line in lines:
        if "Quest footing " not in line:
            continue
        frame, body, helmet, side, *data = line.split("Quest footing ", 1)[1].split()
        i = int(frame)
        assert 0 <= i < len(samples) and side in SIDES and (i, side) not in feet, (hero, i, side)
        assert body == hero and helmet == helmets[i], (hero, i, "wrong outfit", body, helmet, helmets[i])
        z, x, y, toe, bottom = map(float, data)
        assert all(math.isfinite(v) for v in (z, x, y, toe, bottom)), (hero, i, side, "invalid boot")
        foot = getattr(samples[i], side.lower())
        assert min(z, toe) == foot[2], (hero, i, side, "mismatched endpoints")
        feet[i, side] = ((*foot[:2], z), (x, y, toe), bottom)
    assert len(feet) == 2 * len(samples) > 0, (hero, "missing boot frames", len(feet), len(samples))
    return feet


def road_support(samples, feet):
    # The ordinary road floor is at -3 cm. Include the first and last visible
    # transitional steps, excluding the covered move between two different sets.
    moving = [s.frame for s in samples if s.cover <= .98 and 0 < s.travel < 1]
    air = [(min(feet[i, side][2] for side in SIDES) + 3., i) for i in moving]
    slips = []
    for side in SIDES:
        bearing = []
        for a, b in zip(moving, moving[1:]):
            # Foot Placement rolls over the virtual toe. On Rowan that
            # marker can still be on the plane after the boot has lifted.
            if b != a + 1 or max(feet[a, side][2], feet[b, side][2]) + 3. >= .01:
                continue
            ends = zip(feet[a, side][:2], feet[b, side][:2])
            moves = [math.dist(p, q) for p, q in ends if max(abs(p[2] + 3), abs(q[2] + 3)) < .01]
            if moves:
                bearing.append((min(moves), b, side))
        assert bearing, (side, "no sustained support")
        slips.extend(bearing)
    travel.check_support("Trail", air, slips)
    print(f"  fitted bottom {min(air)[0]:.3f} cm at {min(air)[1]}, "
          f"max shared clearance {max(air)[0]:.3f} cm at {max(air)[1]}, "
          f"max bearing step {max(slips)[0]:.3f} cm at {max(slips)[1:]}")


def braking_tick(samples, tick_ms):
    # Pick an actual Quest snapshot boundary during deceleration, not a fixed
    # frame in one randomly recorded encounter.
    choices = [(abs(s.travel - .92), s.frame, s.frame * 1000 // (30 * tick_ms))
               for s in samples if s.arrived and .85 < s.travel < .98 and s.cover == 0
               and s.frame * 1000 // (30 * tick_ms) > (s.frame - 1) * 1000 // (30 * tick_ms)]
    assert choices, "Trail never reached a visible braking tick"
    _, frame, tick = min(choices)
    return frame, tick


def outfit(states, change=None):
    """Hold everything except the headpiece constant. Helm and Crown weigh the same."""
    gear = next(iter(states.values()))["equipment"]
    def dress(i):
        helmet = "Crown" if change is not None and i >= change else "Helm"
        return [[slot, helmet, helmet, "Common", "", ""] if slot == "Helmet" else [slot, *rest]
                for slot, *rest in gear]
    return {name: dict(state, equipment=dress(i)) for i, (name, state) in enumerate(states.items())}


def road(figure, logs):
    hero = HEROES[figure]
    def crossing(name, route, states):
        path = travel.trace(name, figure)
        if not logs:
            if name != route:
                (travel.TAKES / f"{name}.json").write_text(json.dumps(states))
            path = travel.run(name, host.free_port(), figure)
        travel.check(route, path)
        lines = path.read_text(errors="replace").splitlines()
        samples = [travel.Sample.read(line) for line in lines if travel.TAG in line]
        helmets = [next(row[2] or "Empty" for row in state["equipment"] if row[0] == "Helmet")
                   for state in states.values()]
        tick = next(iter(states.values()))["tickMs"]
        visible = [helmets[s.frame * 1000 // (30 * tick)] for s in samples]
        feet = road_feet(lines, samples, hero, visible)
        road_support(samples, feet)
        return samples, feet

    print(f"{hero} ordinary travel", flush=True)
    trail = json.loads((travel.TAKES / "Trail.json").read_text())
    fixed, boots = crossing("TrailFixed", "Trail", outfit(trail))
    frame, tick = braking_tick(fixed, next(iter(trail.values()))["tickMs"])
    changed, swapped = crossing("TrailHelmet", "Trail", outfit(trail, tick))
    assert any(s.travel == 1 for s in fixed[frame:]), "missing stop"
    stop = next(s.frame for s in fixed[frame:] if s.travel == 1)
    for i in range(frame - 1, stop + 1):
        assert fixed[i] == changed[i] and all(boots[i, k] == swapped[i, k] for k in SIDES), (
            hero, "helmet changed road motion", i, fixed[i], changed[i])
    print(f"  Helm to Crown at {frame}, pelvis and both boots unchanged through {stop}", flush=True)
    for key in ("BossDeath", "DungeonDeath"):
        crossing(key, key, json.loads((travel.TAKES / f"{key}.json").read_text()))


def record_study(figure, files, light):
    with playtest.disposable("WalkStudy-") as game:
        game.start(False, ["-nullrhi", "-ExecCmds=t.MaxFPS 0"])
        game.send(["type Nia", *(["key Right"] if figure == "female" else []), "key Enter", "key Enter"])
        game.skip_opening()
        # At .30 load with ordinary shoes, forgetting the stance produced
        # the original 7.24 cm step in the offline walk. Keep the .98 case too.
        items = (5, 1, 1, 1, 3, 1, 1) if light else (5, 3, 2, 2, 4, 1, 1)
        expected = (["Greatsword", "Leather Armor", "Cap", "Gloves", "Shoes", "Amulet", "Ring"] if light else
                    ["Greatsword", "Plate Mail", "Helm", "Gauntlets", "Sabatons", "Amulet", "Ring"])
        game.send(["send Debug:Do:speed:0", "send Debug:Do:gear.none",
                   *(f"send Debug:Do:gear.slot.{slot}:{item}" for slot, item in enumerate(items))])
        state = game.frame()
        assert state["figure"] == figure and [row[2] for row in state["equipment"]] == expected, state["equipment"]
        for swap, path in zip((0, CHANGE), files):
            folder = game.home / path.stem
            folder.mkdir()
            game.send([f"tune Quest.WalkSwapAt {swap}", f"record 30 {folder}", "film Walk"])
            end = time.monotonic() + 600
            while not (folder / "done").is_file():
                if time.monotonic() >= end:
                    raise TimeoutError(f"Walk study did not end for {path.stem}")
                game.send(["wait 1"])
            game.send(["wait 1"])
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(folder / "joints.tsv", path)
            print(f"Recorded {path}", flush=True)


def study_rows(path, hero, swap, light=False):
    before, after = ("Cap", "Coif") if light else ("Helm", "Crown")
    with path.open() as stream:
        rows = {}
        for line in csv.DictReader(stream, delimiter="\t"):
            row = {k: float(v) for k, v in line.items()}
            i = round(row["time"] * 30)
            assert i not in rows and all(map(math.isfinite, row.values())), (path, i, "invalid frame")
            assert row["time"] == round(i / 30, 4), (path, i, "off the 30 Hz clock")
            assert row["Aspen"] == (hero == "Aspen"), (path, i, "wrong body")
            switched = swap and i >= CHANGE
            assert (row[before], row[after]) == (not switched, switched), (path, i, "wrong helmet")
            rows[i] = row
    assert list(rows) == list(range(1, len(rows) + 1)) and len(rows) >= 1926, (path, "incomplete Walk study")
    return rows


def vertex_step(a, b, side):
    # The lowest vertex can change while a toe rolls. Never measure the
    # distance between two different vertices as the slide of one.
    if (a[side + "Down"] and b[side + "Down"] and a[side + "Index"] == b[side + "Index"]
            and max(a[side + "Bottom"], b[side + "Bottom"]) < .01):
        return math.hypot(*(b[side + axis] - a[side + axis] for axis in "XY"))
    return None


def study_support(rows):
    for cut, lane in enumerate(LANES):
        indices = [i for i, row in rows.items() if row["cut"] == cut]
        assert indices, f"Walk study skipped {lane}"
        low = min((rows[i][side + "Bottom"], i, side) for i in indices for side in SIDES)
        high = max((min(rows[i][side + "Bottom"] for side in SIDES), i) for i in indices)
        moves = [(step, i, side) for i in indices[1:] if rows[i - 1]["cut"] == cut for side in SIDES
                 if (step := vertex_step(rows[i - 1], rows[i], side)) is not None]
        for side in SIDES:
            assert any(key == side for _, _, key in moves), (lane, side, "no sustained supporting vertex")
        print(f"  {lane} lowest vertex {low[0]:.3f} cm at {low[1:]}, "
              f"max shared clearance {high[0]:.3f} cm at {high[1]}, "
              f"max bearing step {max(moves)[0]:.3f} cm at {max(moves)[1:]}")
        assert low[0] >= gait.LIMITS["deepest"][0], (lane, "boot through ground", low)
        assert high[0] < 2., (lane, "both boots off ground", high)
        assert max(moves)[0] <= gait.LIMITS["slide"][1], (lane, "sliding boot", max(moves))


def check_swap(fixed, changed):
    assert fixed.keys() == changed.keys(), "Walk study durations differ"
    for i, cut in ((883, 5), (CHANGE - 1, 6), (CHANGE, 6), (1164, 7)):
        assert fixed[i]["cut"] == changed[i]["cut"] == cut, ("wrong lane", i)
        print(f"  sample {i}, fixed and changed boot clearances in cm",
              [[take[i][side + "Bottom"] for side in SIDES] for take in (fixed, changed)])
    for rows in (fixed, changed):
        delta = gait.slid([gait.Frame(rows[CHANGE - 1]), gait.Frame(rows[CHANGE])])[0]
        print(f"  {CHANGE - 1} to {CHANGE} sole step {delta:.3f} cm")
        assert delta <= gait.LIMITS["slide"][1], ("support slipped during stop", delta)
        # By the swap both heels have settled. Keep them on the floor as
        # the chest breathes, even when the other foot could carry the load.
        for i, row in rows.items():
            if i >= CHANGE - 1 and row["cut"] == 6:
                for side in SIDES:
                    assert row[side + "Down"] and row[side + "Bottom"] < .01, (
                        i, side, "no fitted support at the stop", row[side + "Bottom"])
    # Staged idle used to run on wall time. Rule out different poses before
    # the swap as well as changes to the following steps or weight transfer.
    for i in fixed:
        for field in ("cut", "walk", "steps", "heading", "LeadDown", "RearDown"):
            assert fixed[i][field] == changed[i][field], (i, field, "different Walk study control")
        for key in ("Pelvis", "LeadFoot", "RearFoot"):
            d = math.dist(*[[rows[i][key + "." + axis] for axis in "xyz"] for rows in (fixed, changed)])
            assert d <= .01, (i, key, "different pose before swap" if i < CHANGE else "helmet changed stance", d)
        for side in SIDES:
            gap = abs(fixed[i][side + "Bottom"] - changed[i][side + "Bottom"])
            assert gap <= .01, (i, side, "different fitted support", gap)


def study(figure, logs, light=False):
    hero = HEROES[figure]
    name = hero + ("-Light" if light else "")
    print(f"{name} staged Walk study", flush=True)
    files = [travel.LOGS / f"WalkStudy-{name}-{label}.tsv" for label in ("Fixed", "Helmet")]
    if not logs:
        record_study(figure, files, light)
    fixed, changed = (study_rows(path, hero, swap, light) for path, swap in zip(files, (False, True)))
    check_swap(fixed, changed)
    study_support(fixed)
    study_support(changed)
    assert gait.check(files) == 0, (hero, "level Walk study failed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--logs", action="store_true", help="recheck the saved traces without launching Unreal")
    parser.add_argument("--study", action="store_true", help="run the staged Walk lanes instead of ordinary travel")
    parser.add_argument("--light", action="store_true", help="use the .30 load Cap to Coif Walk study")
    parser.add_argument("--figure", choices=HEROES, help="check only one hero")
    args = parser.parse_args()
    if args.light and not args.study:
        parser.error("--light needs --study")
    for body in ([args.figure] if args.figure else HEROES):
        if args.study:
            study(body, args.logs, args.light)
        else:
            road(body, args.logs)

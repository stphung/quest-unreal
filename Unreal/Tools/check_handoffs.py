"""Check the current equipped actor across theater holds, Escape and re-equipped replay.

These are isolated playtest replays. They don't award Journey entries or exercise
the trigger that first earns a scene. The road and Deep guides are separate.
"""
import argparse
from dataclasses import dataclass
import math
from pathlib import Path

from check_scenes import scene_names
from playtest import ROOT, disposable, written


@dataclass
class Sample:
    name: str
    time: float
    duration: float
    binding: str
    staged: bool
    gear: tuple
    joints: dict


def sample(lines, hero, expected, second):
    if lines[1] != hero:
        raise ValueError(f"{expected} shows {lines[1]} instead of {hero}")
    roles = [line.split()[1:] for line in lines if line.startswith("role ")]
    gear = [tuple(line[5:].split("|")) for line in lines if line.startswith("gear ")]
    if len(roles) != 1 or len(roles[0]) < 7 or len(gear) != 1 or len(gear[0]) != 7:
        raise ValueError(f"{expected} missing role or equipment")
    # Editor actor labels can include spaces, e.g. Quest Scene Hero 0_1.
    name, time, duration, sequence, *actor, staged, encore = roles[0]
    binding = " ".join(actor)
    time, duration = float(time), float(duration)
    if (name != expected or not math.isfinite(time) or not math.isfinite(duration)
            or abs(time - second) > .001 or not 0 <= time <= duration):
        raise ValueError(f"Requested {expected} at {second}, saw {name} at {time} of {duration}")
    if sequence not in ("0", "1") or binding == "None" or (binding != "-") != (sequence == "1"):
        raise ValueError(f"{name} stale or missing Sequencer actor {binding}")
    if expected == "-":
        if staged != "0" or sequence != "0":
            raise ValueError(f"Scene still owns {hero} after skip")
    elif encore != "1" or duration <= 0:
        raise ValueError(f"{name} is not replaying")
    joints = {}
    for line in lines:
        if not line.startswith("joint "):
            continue
        _, bone, x, y, z = line.split()
        point = tuple(map(float, (x, y, z)))
        if bone in joints or not all(map(math.isfinite, point)):
            raise ValueError(f"{name} invalid {bone}")
        joints[bone] = point
    if set(joints) != {"Pelvis", "Chest", "Head", "Grip", "GuardGrip", "LeadFoot", "RearFoot"}:
        raise ValueError(f"{name} missing rendered joints")
    if any(math.dist(joints["Pelvis"], point) < 1 for key, point in joints.items() if key != "Pelvis"):
        raise ValueError(f"{name} collapsed pose on {hero}")
    return Sample(name, time, duration, binding, staged == "1", gear[0], joints)


def run(hero, names, destination):
    with disposable("Handoff-") as game:
        game.start(False, ["-QuestSceneAudit", "-QuestQuality=Smooth"])
        choose = ["key Right"] if hero == "Aspen" else []
        game.send(["type Ari", *choose, "key Enter", "wait 0.4", "key Enter"])
        game.skip_opening()
        game.send(["send Debug:Do:speed:0", "wait 1"])

        def read(tag, name="-", second=0.):
            target = destination / f"{hero}-{tag}.txt"
            orders = [f"film {name} {second:.4f}", "wait 0.5"] if name != "-" else []
            game.send([*orders, f"scene {target}"], timeout=300)
            return sample(written(target).decode().splitlines(), hero, name, second)

        for label, items, weapon, helmet in (("Plain", (1, 1, 1), "Sword", "Cap"),
                                            ("Plate", (5, 3, 2), "Greatsword", "Helm")):
            game.send([f"send Debug:Do:gear.slot.{i}:{item}" for i, item in enumerate(items)] + ["wait 1"])
            before = read(label)
            if (before.gear[0], before.gear[2]) != (weapon, helmet):
                raise ValueError(f"{hero} expected {weapon} and {helmet}, saw {before.gear}")
            for name in names:
                tag = f"{label}-{name}"
                first = read(tag + "-entry", name, .1)
                last = read(tag + "-exit", name, first.duration - .1)
                if first.binding != last.binding:
                    raise ValueError(f"{name} changed bound actor during playback")
                game.send(["key Escape", "wait 2"])
                after = read(tag + "-return")
                if after.gear != before.gear:
                    raise ValueError(f"{name} returned {after.gear} instead of {before.gear}")
                print(hero, tag, first.binding, "staged", first.staged, last.staged, "restored", after.gear, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenes", nargs="*")
    args = parser.parse_args()
    names = [name for name in scene_names(ROOT / "Source/Quest") if name != "Walk"]
    if not names or set(args.scenes) - set(names):
        parser.error("Select a theater moment from " + " ".join(names))
    # Keep each run's pose evidence separate, even after a failure.
    from tempfile import mkdtemp
    destination = Path(mkdtemp(prefix="Handoffs-", dir=ROOT / "Saved"))
    print(destination, flush=True)
    for hero in ("Aspen", "Rowan"):
        run(hero, args.scenes or names, destination)


if __name__ == "__main__":
    main()

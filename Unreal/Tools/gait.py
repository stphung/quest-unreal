"""Joint angles, sway, step width and foot slide of a recorded walk, beside those of a person.

A recording is the table that Debug.cpp writes beside the pictures of a scene.
The person is the mean of 42 healthy adults, barefoot over ground at the pace they chose. See WALKING.md.
"""
from __future__ import annotations

import csv
import math
from pathlib import Path

# Percent of a stride from one heel strike to the next strike of the same foot,
# every five percent. Fukuchi et al. 2018, both legs, walking over ground.
PERSON = {
    "hip": (30.7, 29.9, 28.7, 24., 18.7, 13.4, 7.9, 3.1, -1., -4.8, -7.6, -8.6, -5.5, 2.6, 12.8, 21.6, 27.5, 31., 31.9, 30.8, 30.4),
    "knee": (0.9, 6.8, 14.4, 15.3, 13., 10., 6.9, 4.6, 3.6, 4.1, 7.4, 14.5, 28.3, 46.7, 59.6, 61.9, 54.7, 40.1, 20.6, 3.3, 0.5),
    "foot": (22.9, 9.6, 2., 0.8, 0.4, 0., -0.5, -1.3, -2.7, -5.6, -11.3, -22.9, -45.1, -63.9, -61.8, -48.8, -30.8, -11.4, 6.7, 20.3, 22.9),
    "drop": (0.6, 1.8, 3.9, 5.1, 4.6, 2.9, 1.3, 0.1, -0.3, -0.3, -0.5, -1.7, -3.8, -5.1, -4.7, -3., -1.3, -0.2, 0.3, 0.3, 0.5),
    "turn": (5.8, 6., 4.5, 3.7, 3.7, 2.8, 1.1, -0.7, -2.4, -4.2, -5.6, -5.9, -4.6, -3.7, -3.7, -2.9, -1.1, 0.8, 2.5, 4.3, 5.6),
}


def person(name, share):
    """The curve of a person at this share of a stride."""
    row, at = PERSON[name], share % 1. * 20
    low = int(at)
    return row[low] + (row[min(low + 1, 20)] - row[low]) * (at - low)


def sub(a, b):
    return [x - y for x, y in zip(a, b)]


def size(a):
    return math.sqrt(sum(x * x for x in a))


def turned(q, v):
    x, y, z, w = q
    t = (2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0]))
    return [v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0]]


class Frame:
    def __init__(self, row):
        number = {name: float(value) for name, value in row.items()}
        self.time, self.cut, self.walk, self.steps = number["time"], int(number["cut"]), number["walk"], number["steps"]
        self.heading = math.radians(number["heading"])
        self.point, self.turn = {}, {}
        self.bend = {key: number.get(key + "Bend", 0.) for key in ("Lead", "Rear")}
        # Recordings from before the study don't say how the boots are cut. These are the broad ones.
        self.boot = tuple(number.get(name, usual) for name, usual in (("Heel", 10.), ("Ball", 16.), ("Toe", 33.), ("Sole", 13.)))
        # Positions are recorded to .001 cm and boot dimensions to .01 cm.
        # A heel even a millimetre up is still moving into contact.
        self.close = .01
        for name in number:
            if name.endswith(".x"):
                self.point[name[:-2]] = [number[f"{name[:-2]}.{axis}"] for axis in "xyz"]
            elif name.endswith(".qx"):
                self.turn[name[:-3]] = [number[f"{name[:-3]}.q{axis}"] for axis in "xyzw"]

    def local(self, v):
        """To the lead side, ahead and up, for a direction or a distance from the hero."""
        c, s = math.cos(self.heading), math.sin(self.heading)
        return [s * v[0] - c * v[1], c * v[0] + s * v[1], v[2]]

    def at(self, name):
        return self.local(sub(self.point[name], self.point["Feet"]))

    def way(self, part, v):
        return self.local(turned(self.turn[part], v))


def read(path):
    with Path(path).open() as file:
        return [Frame(row) for row in csv.DictReader(file, delimiter="\t")]


def degrees(a):
    return math.degrees(a)


def spots(boot, ankle, ahead, up, bend):
    """The heel, the ball and the tip of a boot that bends at the ball."""
    heel, ball, toe, high = boot
    c, s = math.cos(math.radians(bend)), math.sin(math.radians(bend))
    at = {name: [a + b * y - d * high for a, b, d in zip(ankle, ahead, up)] for name, y in (("heel", -heel), ("ball", ball))}
    at["toe"] = [a + (b * c + d * s) * (toe - ball) for a, b, d in zip(at["ball"], ahead, up)]
    return at


def measure(frames):
    """Every number that the study compares, from one stretch of steady walking."""
    out = {}
    rows = []
    for f in frames:
        # The hero's own lead side, whichever way the axes of the engine turn.
        side = 1. if f.way("Hips", (1, 0, 0))[0] > 0 else -1.
        row = {"steps": f.steps, "time": f.time, "side": side}
        for key, leg in (("Lead", 0.), ("Rear", .5)):
            hip, knee, ankle = f.at(key + "Thigh"), f.at(key + "Calf"), f.at(key + "Foot")
            thigh, shank = sub(knee, hip), sub(ankle, knee)
            cosine = sum(a * b for a, b in zip(thigh, shank)) / (size(thigh) * size(shank))
            ahead, up = f.way(key + "Sole", (0, 1, 0)), f.way(key + "Sole", (0, 0, 1))
            row[key] = {
                "hip": degrees(math.atan2(thigh[1], -thigh[2])), "knee": degrees(math.acos(max(-1, min(1, cosine)))),
                "foot": degrees(math.asin(max(-1, min(1, ahead[2])))), "toes out": degrees(math.atan2(ahead[0], ahead[1])),
                "ankle": ankle, "knee at": knee, "hip at": hip, "leg": size(thigh) + size(shank),
                "down": f.close > min(spot[2] for spot in spots(f.boot, ankle, ahead, up, f.bend[key]).values()),
                "low": min(spot[2] for spot in spots(f.boot, ankle, ahead, up, f.bend[key]).values()),
            }
            row[key]["share"] = (f.steps + leg) % 1.
        for part, name in (("Hips", "pelvis"), ("Ribs", "chest"), ("Look", "head")):
            across, ahead, up = f.way(part, (1, 0, 0)), f.way(part, (0, 1, 0)), f.way(part, (0, 0, 1))
            row[name + " turn"] = degrees(math.atan2(across[1], across[0] * side)) * 1.
            row[name + " roll"] = degrees(math.asin(max(-1, min(1, across[2]))))
            row[name + " lean"] = degrees(math.atan2(up[1], up[2]))
        shoulders = sub(f.at("GuardArm"), f.at("SwordArm"))
        row["shoulders turn"] = degrees(math.atan2(shoulders[1], shoulders[0] * side))
        row["shoulders roll"] = degrees(math.atan2(shoulders[2], math.hypot(shoulders[0], shoulders[1])))
        for key, bones in (("sword", ("SwordArm", "Forearm", "Grip")), ("guard", ("GuardArm", "GuardForearm", "GuardGrip"))):
            a, b, c = (f.at(bone) for bone in bones)
            upper, lower = sub(b, a), sub(c, b)
            row[key + " arm"] = degrees(math.atan2(upper[1], -upper[2]))
            row[key + " elbow"] = degrees(math.acos(max(-1, min(1, sum(x * y for x, y in zip(upper, lower)) / size(upper) / size(lower)))))
            row[key + " hand"] = c
        row["pelvis at"], row["head at"], row["chest at"] = f.at("Pelvis"), f.at("Head"), f.at("Chest")
        rows.append(row)
    out["rows"] = rows

    def span(values):
        values = list(values)
        return max(values) - min(values)

    leg = sum(r["Lead"]["leg"] + r["Rear"]["leg"] for r in rows) / 2 / len(rows) + frames[0].boot[3]
    out["leg"] = leg
    whole = rows[-1]["steps"] - rows[0]["steps"]
    seconds = rows[-1]["time"] - rows[0]["time"]
    out["steps a minute"] = 120 * whole / seconds
    feet = {key: [r[key]["ankle"] for r in rows] for key in ("Lead", "Rear")}
    middle = {key: [r[key]["ankle"][0] for r in rows if .2 < r[key]["share"] < .4] for key in feet}
    out["step width"] = abs(sum(middle["Lead"]) / len(middle["Lead"]) - sum(middle["Rear"]) / len(middle["Rear"]))
    out["step width, legs"] = out["step width"] / leg
    out["sway"] = span(r["pelvis at"][0] for r in rows)
    out["bounce"] = span(r["pelvis at"][2] for r in rows)
    out["head sway"], out["head bounce"] = span(r["head at"][0] for r in rows), span(r["head at"][2] for r in rows)
    for name in ("pelvis", "chest", "head", "shoulders"):
        out[name + " turn"], out[name + " roll"] = span(r[name + " turn"] for r in rows), span(r[name + " roll"] for r in rows)
        out[name + " usual turn"] = sum(r[name + " turn"] for r in rows) / len(rows)
    out["lean"] = sum(r["chest lean"] for r in rows) / len(rows)
    for arm in ("sword", "guard"):
        out[arm + " arm"], out[arm + " elbow"] = span(r[arm + " arm"] for r in rows), span(r[arm + " elbow"] for r in rows)
        out[arm + " usual elbow"] = sum(r[arm + " elbow"] for r in rows) / len(rows)
    # Whether the curve of the shoulders runs against that of the hips.
    def against(a, b):
        x, y = [r[a] for r in rows], [r[b] for r in rows]
        mx, my = sum(x) / len(x), sum(y) / len(y)
        top = sum((p - mx) * (q - my) for p, q in zip(x, y))
        return top / math.sqrt(max(1e-9, sum((p - mx) ** 2 for p in x) * sum((q - my) ** 2 for q in y)))
    out["turn together"], out["roll together"] = against("chest turn", "pelvis turn"), against("chest roll", "pelvis roll")

    for name in ("hip", "knee", "foot"):
        curve = []
        for step in range(20):
            near = [r[key][name] for r in rows for key in ("Lead", "Rear")
                    if abs((r[key]["share"] - step / 20 + .5) % 1. - .5) < .03]
            curve.append(sum(near) / len(near) if near else float("nan"))
        out[name + " curve"] = curve
    out["legs apart"] = max(abs(sum(r["Lead"][n] for r in rows if abs(r["Lead"]["share"] - s) < .04) / max(1, sum(1 for r in rows if abs(r["Lead"]["share"] - s) < .04))
                                - sum(r["Rear"][n] for r in rows if abs(r["Rear"]["share"] - s) < .04) / max(1, sum(1 for r in rows if abs(r["Rear"]["share"] - s) < .04)))
                            for n in ("knee",) for s in (.1, .3, .7))
    deep, both = 0., 0
    for now in rows:
        down = 0
        for key in ("Lead", "Rear"):
            deep = min(deep, now[key]["low"])
            down += now[key]["down"]
        both += down == 2
    out["deepest"], out["both feet down"] = deep, both / len(rows)
    return out


def slid(frames):
    """How far each sole moves on the ground between landing and lifting, at most, in cm."""
    worst, total = 0., {}
    for key in ("Lead", "Rear"):
        last, cut = None, None
        for f in frames:
            ahead, up = turned(f.turn[key + "Sole"], (0, 1, 0)), turned(f.turn[key + "Sole"], (0, 0, 1))
            ankle, ground = f.point[key + "Foot"], f.point["Feet"][2]
            at = spots(f.boot, ankle, ahead, up, f.bend[key])
            if last and f.cut == cut:
                # The spot that bears the weight is the one that is down in both pictures and moves least.
                moves = [math.hypot(at[p][0] - last[p][0], at[p][1] - last[p][1]) for p in at
                         if at[p][2] - ground < f.close and last[p][2] - ground < f.close]
                if moves:
                    total[key] = total.get(key, 0.) + min(moves)
                    worst = max(worst, min(moves))
            last, cut = at, f.cut
    return worst, sum(total.values())


ROWS = (
    # What, the name of the measure, and what it is for a person.
    ("Steps a minute", "steps a minute", "100 to 115 at this pace"),
    ("Step width in leg lengths", "step width, legs", "0.13"),
    ("Step width, cm", "step width", ""),
    ("Hips from side to side, cm", "sway", "5 to 9 at this size"),
    ("Hips up and down, cm", "bounce", "4 to 6 at this size"),
    ("Head from side to side, cm", "head sway", "as the hips or less"),
    ("Head up and down, cm", "head bounce", "4 to 6"),
    ("Hips turn, degrees", "pelvis turn", "14"),
    ("Hips roll, degrees", "pelvis roll", "11"),
    ("Chest turn, degrees", "chest turn", "about 8"),
    ("Chest roll, degrees", "chest roll", "2 to 4"),
    ("Shoulder line turn, degrees", "shoulders turn", ""),
    ("Shoulder line roll, degrees", "shoulders roll", ""),
    ("Chest and hips turn together", "turn together", "-1, against each other"),
    ("Chest and hips roll together", "roll together", "below 0"),
    ("Chest usually turned, degrees", "chest usual turn", "0"),
    ("Head turn, degrees", "head turn", "under 5"),
    ("Lean ahead, degrees", "lean", "2 to 5"),
    ("Sword arm swing, degrees", "sword arm", "30 to 40"),
    ("Guard arm swing, degrees", "guard arm", "30 to 40"),
    ("Sword elbow bend, usual", "sword usual elbow", "20 to 35"),
    ("Guard elbow bend, usual", "guard usual elbow", "20 to 35"),
    ("Both feet down, share", "both feet down", "0.20 to 0.25"),
    ("One knee against the other, degrees", "legs apart", "0"),
    ("Deepest under the ground, cm", "deepest", "0"),
    ("Most slide in a picture, cm", "slide", "0"),
)


# What a recording in the real game must keep to. The walk before this study broke most of them.
LIMITS = {
    "step width, legs": (.07, .22), "sway by width": (.12, .5), "bounce": (1.5, 7.), "head turn": (0., 7.),
    "chest roll": (0., 4.5), "turn together": (-1., -.3), "roll together": (-1., .3), "chest usual turn": (-2.5, 2.5),
    "bearing knee": (3., 26.), "both feet down": (.13, .32), "legs apart": (0., 5.), "deepest": (-1.2, 1.), "slide": (0., .6),
}


def steady(frames):
    """The level stretch that is filmed from the side."""
    return [f for f in frames if f.cut <= 4]


def study(path, sole):
    frames = steady(read(path))
    for f in frames:
        f.boot = tuple(v * sole for v in f.boot[:3]) + f.boot[3:]
    out = measure(frames)
    out["sway by width"] = out["sway"] / out["step width"]
    out["bearing knee"] = sum(out["knee curve"][4:9]) / 5
    out["slide"], out["slid"] = slid(frames)
    return out


def studies(paths):
    # An old recording of slender boots gets their share of the broad ones after a colon.
    made = []
    for path in paths:
        name, _, sole = str(path).rpartition(":")
        if not name or not name.endswith(".tsv"):
            name, sole = str(path), ""
        made.append((Path(name).stem, study(name, float(sole or 1))))
    return made


def check(paths):
    """Say what is wrong with each recording, and return how much there was."""
    wrong = 0
    for name, m in studies(paths):
        for key, (least, most) in LIMITS.items():
            if not least <= m[key] <= most:
                print(f"{name}: {key} is {m[key]:.2f}, wanted {least:g} to {most:g}")
                wrong += 1
        print(f"{name}: {len(LIMITS)} measures taken")
    return wrong


def report(paths):
    made = studies(paths)
    print(f"{'':38}" + "".join(f"{name[:18]:>20}" for name, _ in made) + "   a person")
    for label, key, usual in ROWS:
        print(f"{label:38}" + "".join(f"{m[key]:20.2f}" for _, m in made) + f"   {usual}")
    for joint in ("hip", "knee", "foot"):
        print(f"\n{joint}, every 5% from heel strike")
        print(f"{'  a person':22}" + "".join(f"{v:5.0f}" for v in PERSON[joint][:20]))
        for name, m in made:
            print(f"  {name[:19]:20}" + "".join(f"{v:5.0f}" for v in m[joint + " curve"]))

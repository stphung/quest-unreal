"""Layer 24. The dedications scratched into the lintel are names from the current roster."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.022, 0x7d63d0, 1.5, 30), sky=0x06050d, glow=.46, exposure=.62)
NIGHT = paint(0x3a3158, .88, top=0x64539a, under=0x0a0814)
SLATE = paint(0x4b4270, .9, top=0x7a69ac, under=0x0d0a18, bump=.5)
flags(NIGHT, -9, 9, -7, 6, 0, 6, 1.3)
masonry(NIGHT, -10, 10, 0, 9, 4.6, 4, .84, 1.7, hole=lambda x, z: abs(x) < 2.7 and z < 5.2)
for s in (-1, 1):
    for i in range(5):
        block((1.05, 1.1, .78), SLATE, .07, (s * 2.55, 4.1, .4 + i * .8), (0, 0, .02 * (-1) ** i), seed=i, wobble=.03)
block((7.2, 1.25, 1.9), SLATE, .1, (0, 4.05, 4.95), seed=2, wobble=.05)
block((7.7, 1.4, .34), SLATE, .08, (0, 4.05, 6.06), seed=3, wobble=.04)
block((4.2, .3, 4.2), own(emit(0x5b2fd0, .12, "beyond")), .05, (0, 7.4, 2))
light((0, 6.4, 2.6), 0x8a5cff, 380, 1, shadow=False)
NAMES = ("HOLT THE IMMOVABLE", "HILDE THE FAR-EYED", "ZORA VITALKEEPER", "QUILL RUNEWEAVER", "DAGNA WRENCHBORN")
SPOTS = ((-1.72, 5.42), (1.72, 5.42), (-1.72, 4.95), (1.72, 4.95), (0, 4.47))
lines = []
for name, (x, z) in zip(NAMES, SPOTS):
    m = own(emit(0xffb45a, .0, "cut"))
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = rgb(0x120d20, 1)
    marks = []
    n = len(name)
    for i, ch in enumerate(name):
        if ch != " ":
            marks.append(carve(ch, (x + (i - (n - 1) / 2) * .182, 3.405, z), .262, m, depth=.008))
    lines.append((marks, m))
grit = Sparks(46, 0xffc98a, .011, 9., 4, 1.1, .7, 5.)
crew = party((("Vanguard", -1.35, .2, 0, 82), ("Scout", 1.25, .55, 0, 100)), 105)
light((-5, -5, 5.5), 0xb9a4ff, 240, 3, "AREA", look=(0, 3, 4))
sweep = light((0, 1.3, 4.2), AMBER, 0, .3)
dust = Motes(140, ((-5, -4, 0), (5, 4, 7)), 0xcbb4ff, .008, 2.4, (0, 0, .06), 3)
LENGTH = 7.4
START = (-3, -3, -3, -3, 3.0)


def frame(t):
    k = ease(0, 3.2, t)
    camera((lerp(-1.5, .15, k), lerp(-6.4, -3.6, k), lerp(2.2, 3.5, k)), (0, 3.4, lerp(3.6, 4.82, k)), 32, V((0, 3.4, 4.9)), 3.2)
    sweep.location = (lerp(-2.6, 2.2, ease(.8, 3.2, t)) - 2.0 * ease(3., 3.6, t), 2.3, 4.7)
    sweep.data.energy = 46 * ease(.4, 1.2, t)
    for j, (marks, m) in enumerate(lines):
        s0 = START[j]
        fresh = 0.
        for i, o in enumerate(marks):
            cut = s0 + i * .15
            hide(o, t < cut)
            if j == 4 and cut <= t:
                fresh = max(fresh, exp(-(t - cut) * 1.1))
        power(m, .0 + 1.9 * fresh)
    # The last name is still being cut. Nobody is holding a chisel.
    marks = lines[4][0]
    i = int((t - START[4]) / .15)
    if 0 <= i < len(marks):
        grit.update(marks[i].location + V((0, -.06, 0)), (t - START[4]) % .15 + .03)
    else:
        grit.update((0, 0, 0), -1)
    for i, (m, lamp) in enumerate(crew):
        m.stand(t, i * 2)
        turn = ease(5.6, 6.5, t)
        m.pitch("Head", -24 + 14 * turn, yaw=(26 if i == 0 else -26) * turn)
        m.apply()
        lamp.update(t, i, 1., 1.)
    dust.update(t)


shoot("lintel", LENGTH, frame)

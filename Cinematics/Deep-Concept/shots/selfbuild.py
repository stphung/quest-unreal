"""Layer 26. No ground here in any physical sense. The outpost assembles itself.
Your mercs stood where it should be."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.007, 0x9a6fc0, 3, 60), sky=0x0b0718, glow=.46)
STAR = paint(0x3a2f55, .8, top=0x8a6fb8, under=0x0a0714)
rng = random.Random(3)
isles = []
for i in range(20):
    a = rng.uniform(-1.3, 1.3)
    d = rng.uniform(16, 36)
    at = V((d * sin(a), d * cos(a), rng.uniform(-10, 11)))
    k = rng.uniform(.6, 2.8)
    isles.append((place(boulder(i % 9, STAR, squash=(1, .8, .62), level=3), at, (i, i, i), k), at, i))
stars = Motes(800, ((-46, 26, -28), (46, 52, 30)), 0xfff0ff, .05, 5., (0, 0, 0), 3, .02)
gate_ = own(emit(0xffb8f2, 4., "gate"))
for r, w in ((8.4, .2), (7.2, .09), (9.8, .06)):
    tube([(r * cos(a) + 5, 40, 4 + r * sin(a)) for a in np.linspace(0, tau, 97)], w, gate_, 8, closed=False)
S = 1.5
camp = Outpost((0, 0, 0), S)
DECK = .87 * S
light((5, 32, 4), 0xff9cf0, 9000, 4, shadow=False)
light((-8, -8, 8), 0xc9a4ff, 900, 4, "AREA", look=(0, 0, 2))
light((8, -6, 4), 0xff9ce4, 460, 4, "AREA", look=(0, 0, 2))
light((0, -10, 3), 0xffe0c0, 300, 4, "AREA", look=(0, 0, 2))
# They hold the places where the walls will be, on nothing at all.
SPOTS = (("Saboteur", -2.15, -1.15, -50), ("Medic", -.7, -1.35, -72), ("Arcanist", .85, -1.3, -98), ("Vanguard", 2.35, -1.05, -124))
crew = party([(w, x, y, DECK, a) for w, x, y, a in SPOTS], 60)
# Where a boot rests, the dark agrees to be a floor.
agree = own(emit(0xffc6f4, 1.6, "agree"))
steps = [[tube([(r * cos(a), r * sin(a), 0) for a in np.linspace(0, tau, 49)], .012, agree, 5, closed=False) for r in (.55, .85)] for _ in SPOTS]
LENGTH = 7.4


def frame(t):
    k = ease(0, LENGTH, t)
    camera((lerp(3.2, -1.6, k), lerp(-9.4, -12.6, k), lerp(1.5, 3.6, k)), (lerp(.5, .1, k), 0, lerp(2.2, 2.9, k)), 30)
    u = clamp((t - .5) / 5.7)
    camp.gather(u, t, 10., 5)
    stood = ease(.26, .5, u)
    for i, (m, lamp) in enumerate(crew):
        w, x, y, a = SPOTS[i]
        bob = .06 * sin(t * 1.1 + i * 1.7) * (1 - stood)
        m.root.location.z = DECK + bob
        m.stand(t, i * 2)
        look = ease(1.2 + .2 * i, 2.4 + .2 * i, t) * (1 - ease(5.6, 6.6, t))
        m.pitch("Head", -20 * look + 12 * (1 - ease(.6, 1.6, t)), yaw=(38 if i < 2 else -38) * look)
        m.apply()
        lamp.update(t, i, 1., 1.)
        for j, o in enumerate(steps[i]):
            q = (t * .5 + i * .23 + j * .5) % 1
            o.location = (x, y, DECK - .02 + bob)
            o.scale = (.5 + .9 * q, .5 + .9 * q, 1)
            hide(o, stood > .9)
    power(agree, 1.7 * (1 - stood))
    for o, at, i in isles:
        o.location = at + V((0, 0, .5 * sin(t * .4 + i)))
        o.rotation_euler = (i + t * .03, i, i + t * .05)
    stars.update(t)


shoot("selfbuild", LENGTH, frame)

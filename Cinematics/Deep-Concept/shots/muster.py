"""The Muster. Recruits wait at the mouth of the shaft. The one you hire takes a lantern."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.013, 0x7f8fc4, 2, 46), sky=0x0a1020, glow=.42)
STONE = paint(0x4a5270, .88, top=0x707c9c, under=0x141826)
DARK = paint(0x2b314a, .92, top=0x48547a, under=0x0b0e18)
WOOD, IRON = paint(0x6a452b, .85, top=0x9a6d42), paint(0x343845, .5, .75)
GOLD = paint(0xc98f38, .4, .75, bump=.05)

flags(STONE, -13, 13, -5.6, 5.4, 0, 3, 1.25)
# A round well, wide enough for the hoist.
WELL = V((0, 9.8, 0))
for i in range(30):
    a = tau * i / 30
    block((1.02, .8, .85), STONE, .07, WELL + V((4.6 * cos(a), 4.6 * sin(a), .2)), (0, 0, a + pi / 2))
for j in range(7):
    for i in range(22):
        a = tau * (i + j % 2 * .5) / 22
        if sin(a) > -.2:
            block((1.4, .7, 1.05), DARK, .08, WELL + V((5. * cos(a), 5. * sin(a), -.8 - j * 1.12)), (0, 0, a + pi / 2))
flags(STONE, -13, -5.2, 5.4, 15, 0, 9, 1.25)
flags(STONE, 5.2, 13, 5.4, 15, 0, 11, 1.25)

# The hall, open at the crown so a little of the surface still reaches the floor.
masonry(DARK, -21, 21, 0, 11.5, 16.5, 5, .82, 1.7, hole=lambda x, z: hypot(x, max(0, z - 4.4)) < 5.8)
arch(STONE, (0, 16.1, 0), 11.4, 10.2, 1.5, 15, 1.15)
cave(DARK, -9, 9, -2, 13, 22.5, 2, 2.6)
for s in (-1, 1):
    cave(DARK, s * 15 - 1.5, s * 15 + 1.5, 0, 12, 4, 4 + s, 2.4, 5.)
    for y, h in ((3.2, 9.), (13.6, 9.)):
        lathe([(0, 1.12), (.5, 1.12), (.62, .86), (1.1, .8), (h - .9, .72), (h - .6, .92), (h, 1.2)], STONE, 14, (s * 9.1, y, 0))
        for z in (2.2, 4.4, 6.6):
            lathe([(0, .8), (.03, .9), (.2, .9), (.24, .8)], GOLD, 14, (s * 9.1, y, z))
    banner((s * 6.55, 15.5, 8.), 1.7, 4.1)
    banner((s * 9.1, 2.05, 6.4), 1.25, 3.)

# The headframe and its wheel. The hoist chains drop into the dark.
for s in (-1, 1):
    for y in (6.4, 13.2):
        timber((s * 3.9, y, 0), (s * 2.2, 9.8, 7.6), .42, WOOD, seed=y)
    timber((s * 2.95, 7.9, 4.), (s * 2.95, 11.7, 4.), .26, WOOD)
timber((-2.9, 9.8, 7.6), (2.9, 9.8, 7.6), .5, WOOD)
wheel = empty((0, 9.8, 7.05))
for r, w in ((1.32, .13), (1.02, .08)):
    tube([(r * cos(a), 0, r * sin(a)) for a in np.linspace(0, tau, 49)], w, IRON, 8, parent=wheel, closed=False)
for i in range(8):
    a = tau * i / 8
    timber((0, 0, 0), (1.3 * cos(a), 0, 1.3 * sin(a)), .11, WOOD, wheel)
lathe([(-.42, .22), (-.38, .3), (.38, .3), (.42, .22)], GOLD, 12, turn=(pi / 2, 0, 0), parent=wheel)
for x in (-1.32, 1.32):
    chain((x, 9.8, 7.), 12, IRON, .42)

# Yggdrasil's root enters here and goes all the way down.
BARK = bark(0x51403f, 0xff5a2c)
root([(3.7, 15.6, 16), (3.4, 14.6, 10.5), (2.4, 13.6, 6.2), (3., 13., 1.8), (2.1, 12.6, -5), (2.4, 12.6, -12)], [1.9, 1.75, 1.5, 1.42, 1.3, 1.2], BARK, 5, 1.1)
root([(9., 17.5, 15), (6.4, 16.2, 10.2), (4.3, 14.8, 7.8), (3.2, 13.7, 5.)], [.8, .62, .5, .3], BARK, 3, 1., 4)
root([(-3.5, 17.5, 15), (-1.1, 16.4, 11), (.9, 15., 8.8), (2., 13.9, 6.4)], [.7, .5, .42, .25], BARK, 3, 1.3, 5)
pulse(BARK, head=60, lit=0, idle=1.7)

# Camp clutter at the edges.
for at, z, t in (((-7.4, 2.7, 0), .95, .3), ((-6.5, 3.2, 0), .8, -.2), ((-7.1, 2.9, .95), .7, .7), ((7.5, 3., 0), 1., -.4)):
    crate(at, z, t)
barrel((6.5, 3.3, 0), 1.25)
barrel((7.1, 2.1, 0), 1.1)
for i, at in enumerate(((-5.7, 2.9, .3), (-5.9, 2.2, .3), (6., 2.5, .3))):
    sack(at, i)

# Brazier on the near left, out of the line of faces.
fires = [Torch((s * 8.2, 2.1, 3.3), 900, size=1.15, seed=s) for s in (-1, 1)]
fires += [Torch((s * 5., 15., 3.4), 760, size=1.1, seed=2 + s) for s in (-1, 1)]

light((-2.5, 13.5, 20), 0x9fc6ff, 26000, .9, "SPOT", look=(.6, 11, 0), spot=40)
light((0, 20.8, 6), 0x5f8cff, 2900, 9, "AREA", look=(0, 12, 5))
light((-6, 9.5, 9.5), 0xffb070, 1500, 1.2, "SPOT", look=(3.4, 14.4, 4), spot=62)
light((7.5, 8.5, 3), 0xff7a45, 900, 1.2, "SPOT", look=(2.6, 13.4, 4), spot=70)
light((0, 3, 10.5), 0x86a4ff, 820, 9, "AREA", look=(0, 10, 0))
light((0, -9, 7.5), 0xffd9ae, 620, 5, "AREA", look=(0, 0, 1.2))
light((-9, -6, 5), 0x86a8ff, 300, 4, "AREA", look=(0, 1, 1.4))
light((0, 11.6, -3.5), 0xff6a35, 700, .8)

# Holt, Hilde, Zora, Quill and Dagna: the five on today's Recruit tab.
LINE = (("Saboteur", -5.3, 1.1, -50), ("Scout", -2.75, .3, -56), ("Vanguard", 0., -.25, -64), ("Medic", 2.8, .3, -76), ("Arcanist", 5.3, 1.1, -100))
crew = []
for i, (who, x, y, turn) in enumerate(LINE):
    f = Figure(who, (x, y, 0), turn, lift=.035)
    lamp = Lamp(f, energy=70)
    crew.append((f, lamp, V((x, y, 0)), turn, i))
light((-4, 4.6, 5.2), 0xffb268, 500, .5, "SPOT", look=(0, 0, 1.5), spot=95)
light((4, 4.6, 5.2), 0x8fb4ff, 560, .5, "SPOT", look=(0, 0, 1.5), spot=95)

dust = Motes(170, ((-9, -4, 0), (9, 12, 8)), 0xffc98a, .008, 3., (.03, 0, .08), 1)
HIRED, STEP, LIT = 2, 1.6, 3.5


def frame(t):
    camera((lerp(-1.5, .55, ease(0, 7.5, t)), lerp(-14.2, -11.6, ease(0, 7, t)), lerp(3.0, 2.35, ease(0, 7, t))),
           (lerp(-.3, .1, ease(0, 7, t)), 1.5, lerp(2.75, 2.35, ease(0, 7, t))), 34, (0, -.6, 1.6), 3.2)
    wheel.rotation_euler = (0, t * .35, 0)
    for f in fires:
        f.update(t)
    for f, lamp, home, turn, i in crew:
        k = ease(STEP, STEP + 1.35, t) if i == HIRED else 0.
        f.root.location = home + V((0, -1.55 * k, 0))
        f.face(turn + (-10 * k if i == HIRED else 0))
        if 0 < k < 1:
            f.walk(t - STEP, .92, 21, 0, 0, 3)
        else:
            f.stand(t, i * 1.7, weapon=0)
        if i == HIRED and t > LIT - .5:
            up = ease(LIT - .5, LIT, t) * (1 - ease(LIT + 1.5, LIT + 2.3, t))
            f.pitch("Head", -9 * up).pitch("BicepNear", 4 - 34 * up).pitch("ElbowNear", -26 * up).pitch("HandNear", -20 * up)
        f.apply()
        glow = back(LIT, LIT + .5, t, 3.) if i == HIRED else 0.
        lamp.update(t, i, max(0, glow) * 1.5, 1.4 if 0 < k < 1 else .8)
    dust.update(t)


shoot("muster", 7.5, frame)

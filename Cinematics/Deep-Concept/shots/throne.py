"""Layer 16. Locate the Drowned King's chamber. The throne faces downward."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.019, 0x4fb8b0, 2, 46), sky=0x030d0d, glow=.46, exposure=.62)
SEA = paint(0x2f5a5c, .7, top=0x55898a, under=0x071416, wet=.3)
DEEP = paint(0x1f4043, .8, top=0x3b6a6a, under=0x050e0f, wet=.2)
C = V((0, 7.4, 0))
glyph = own(emit(0x59f0d8, 1.4, "seal"))
rng = random.Random(4)
# Rings of the lock, stepping down. Every mark on them points in.
for j, (r, z) in enumerate(((7.6, 0), (6.2, -2.4), (5., -5.2), (4., -8.4), (3.2, -12))):
    n = 30 - j * 3
    for i in range(n):
        a = tau * i / n
        block((tau * r / n * 1.02, 1.5, 2.6 if j else .5), SEA if j % 2 == 0 else DEEP, .08, C + V((r * cos(a), r * sin(a), z - (1.3 if j else .25))), (0, 0, a + pi / 2), seed=i % 4, wobble=.02)
    if j:
        for i in range(n // 3):
            a = tau * (i + .5) / (n // 3)
            d = V((cos(a), sin(a), 0))
            q = C + d * (r + .15) + V((0, 0, z + .03))
            s_ = V((-d.y, d.x, 0))
            tube([q + d * .35, q - d * .4, q - d * .1 + s_ * .24, q - d * .4, q - d * .1 - s_ * .24], .035, glyph, 5)
for i in range(120):
    a, r = rng.uniform(0, tau), rng.uniform(8.6, 17)
    p = C + V((r * cos(a), r * sin(a), 0))
    block((rng.uniform(1.2, 2.), rng.uniform(1.2, 1.8), .5), SEA, .07, p + V((0, 0, -.28 + rng.uniform(-.05, .05))), (0, 0, a + rng.uniform(-.1, .1)), seed=i % 5, wobble=.03)
pond = water(-20, 20, -14, 26, -.55, 0x0a4a4e, .06, .4)
cave(DEEP, -20, 20, -1, 15, 21, 7, 2.6, 2.)
for i in range(9):
    a = pi * (i + .5) / 9
    x, y = 13.5 * cos(a), 7.4 + 12.5 * sin(a)
    lathe([(-1, 1.2), (.1, 1.2), (.3, .9), (11, .8), (11.8, 1.2)], SEA, 14, (x, y, 0))
SEAT = V((0, -1.2, .1))
Throne(SEAT, 90, 1.45)
king = Figure("DrownedKing", SEAT + V((0, .3, .25)), 90, 1.62, lift=.05)
guards = []
for i, a in enumerate((-18, 22, 58, 90, 122, 158, 198)):
    q = radians(a)
    f = Figure("DrownedGuard", C + V((8.8 * cos(q), 8.8 * sin(q), 0)), a + 180, 1.12, lift=.03)
    guards.append(f)
core = Core(C + V((0, 0, -11.2)), 18, 1.9)
under = light(C + V((0, 0, -7.6)), CORES[18], 0, 1.2, shadow=False)
shaft_ = light(C + V((0, 0, -2.6)), CORES[18], 0, 1.5, shadow=False)
fall = Motes(520, ((-6.4, 1.2, -12), (6.4, 13.6, 0)), 0xbffff2, .02, 1.4, (0, 0, -5.), 6, .1)
rise = Motes(260, ((-3, 4.4, -11), (3, 10.4, 9)), CORES[18], .024, 7., (0, 0, 1.5), 9, .4)
light((-8, -6, 11), 0x8fe8de, 2100, 1.4, "SPOT", look=(0, 1, 2), spot=60)
light((9, 14, 11), 0x6fd8d0, 1800, 2., "SPOT", look=(0, 7, 0), spot=74)
light((3, -8, 5), 0x7fb8d8, 160, 3, "AREA", look=(0, 0, 2))
LENGTH, ANSWER = 7.2, 3.9


def frame(t):
    k = ease(0, LENGTH - .4, t)
    camera((lerp(-6.6, -2.7, k), lerp(-8.6, -5.4, k), lerp(4.4, 6.7, k)), (lerp(.2, .5, k), lerp(1.6, 4.4, k), lerp(1.9, -1.5, k)), lerp(30, 27, k))
    a = max(0., t - ANSWER)
    glow = .06 + .05 * sin(t * 2) + (1.0 + 1.1 * exp(-a * 1.6)) * ease(ANSWER, ANSWER + .7, t)
    core.update(t, glow, 1500)
    under.data.energy, shaft_.data.energy = 2400 * glow, 900 * glow
    power(glyph, 1.1 + .4 * sin(t * 2.2) + 1.8 * ease(ANSWER, ANSWER + .4, t) * exp(-a * .8))
    hide(rise.obj, t < ANSWER)
    rise.update(a, ease(0, 1, a))
    fall.update(t)
    tide(pond, t)
    king.stand(t * .4, 0, 0)
    turn = ease(ANSWER + .9, ANSWER + 2.9, t)
    king.pitch("Body", 4).pitch("Chest", 15 - 8 * turn, yaw=16 * turn).pitch("Head", 34 - 30 * turn, yaw=62 * turn)
    king.pitch("BicepFar", 24).pitch("ElbowFar", 8)
    king.apply()
    for i, f in enumerate(guards):
        f.stand(t * .3, i * 2, .5)
        f.pitch("Head", 32).pitch("Chest", 12)
        f.apply()


shoot("throne", LENGTH, frame)

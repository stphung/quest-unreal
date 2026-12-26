"""Layer 13. The gate guardian holds a drowned post. It has not moved in centuries. Force it to."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.021, 0x4fc0b8, 2, 52), sky=0x04100f, glow=.46, exposure=.62)
SEA = paint(0x2f5a5c, .7, top=0x55898a, under=0x071416, wet=.3)
DEEP = paint(0x1f4043, .8, top=0x3b6a6a, under=0x050e0f, wet=.2)
masonry(DEEP, -17, 17, -1, 14, 13, 15, 1.05, 2.1, hole=lambda x, z: hypot(x, max(0, z - 6)) < 4.4)
arch(SEA, (0, 12.4, -1), 8.6, 11.4, 1.6, 13, 1.3)
gate = empty((0, 13.2, 0))
bronze = paint(0x54775f, .5, .5, top=0x86a884)
for s in (-1, 1):
    for i in range(4):
        block((.95, .3, 9.6), bronze, .06, (s * (.55 + i * 1.02), 0, 4), parent=gate, seed=i, wobble=.02)
    for z in (1.2, 4.2, 7.2):
        block((4., .16, .42), bronze, .05, (s * 2.1, -.24, z), parent=gate)
for s in (-1, 1):
    for y in (2., 7.):
        broken = s > 0 and y < 3
        lathe([(-1, 1.35), (.1, 1.35), (.3, 1.02), (5 if broken else 11, .9), (5.2 if broken else 11.6, .6 if broken else 1.3)], SEA, 14, (s * 7.6, y, 0))
flags(SEA, -14, 14, -9, 12, -1.0, 7, 1.7, missing=.05)
for i in range(18):
    r = random.Random(i)
    block((r.uniform(.6, 1.6), r.uniform(.5, 1.), r.uniform(.5, .9)), SEA, .07, (r.choice((-1, 1)) * r.uniform(4., 10), r.uniform(-2, 10), -.5), (r.uniform(-.6, .6), r.uniform(-.6, .6), r.uniform(0, 3)), seed=i % 5)
pond = water(-18, 18, -14, 13, 0, 0x0a4a4e, .06, .4)
king = Figure("EchoWarden", (0, 8.4, -1.6), -90, 2.7)
wake_up = petrify(king, 0x4f8078, 0x6affea)
shell = paint(0x8fa69a, .9, top=0xc3d2bf, bump=.2)
weed = paint(0x2f6a4a, .9, top=0x5a9a62, bump=0)
for i in range(16):
    r = random.Random(60 + i)
    x, y, h = r.uniform(-9, 9), r.uniform(1, 11), r.uniform(1., 2.4)
    tube(curve([(x, y, -1), (x + .2, y, h * .3), (x - .1, y, h * .8 - .4)], 5), [.06, .05, .05, .05, .04, .04, .03, .03, .02, .02, .01], weed, 6)
light((0, 16.5, 6), 0x5affe4, 4200, 2, shadow=False)
light((-7, 1, 10), 0x8fe8de, 1500, 1.4, "SPOT", look=(0, 8, 3), spot=60)
light((7, -4, 7), 0x7fb8d8, 420, 5, "AREA", look=(0, 6, 2))
wake = light((0, 5.4, 6.2), 0x6affea, 0, .5)
crew = party((("Vanguard", -1.9, -3.3, -.62, 74), ("Scout", 2.6, -2.9, -.62, 104), ("Medic", -4.3, -2.3, -.62, 66), ("Arcanist", 4.7, -1.9, -.62, 116)), 90)
rings = [tube([(cos(a), sin(a), 0) for a in np.linspace(0, tau, 65)], .012, own(emit(0xbffff4, .9, "ripple")), 5, closed=False) for _ in range(5)]
silt = Motes(320, ((-2.4, 6.2, 1), (2.4, 10, 8.6)), 0xa8d8cc, .03, .5, (0, 0, -1.7), 4, .15)
dust = Motes(150, ((-9, -6, 0), (9, 10, 9)), 0xbffff2, .012, 2.4, (0, 0, .05), 3)
LENGTH, WAKE = 7.6, 3.1


def frame(t):
    k = ease(0, LENGTH, t)
    camera(V((lerp(-1.6, .9, k), lerp(-11.2, -9.7, k), lerp(1.15, 1.0, k))) + quake(t, WAKE + .8, .05, 2.2), V((0, 6, lerp(2.6, 3.7, k))) + quake(t, WAKE + .8, .03, 2.2), 27)
    on = ease(WAKE, WAKE + .25, t) * (.65 + .35 * (sin(t * 34) > -.2 or t > WAKE + .5))
    wake_up(6.5 * on)
    wake.data.energy = 520 * on
    r = ease(WAKE + .5, WAKE + 2.6, t)
    king.shift = V((0, 0, -12 * (1 - r)))
    king.leg("Near", 14, drop=13 - 11 * r)
    king.leg("Far", -14, drop=13 - 11 * r)
    king.pitch("Body", 7 * (1 - r)).pitch("Chest", 15 * (1 - r) - 3 * r).pitch("Head", 34 * (1 - r) + 14 * r)
    up = ease(WAKE + 1.5, WAKE + 3.1, t)
    king.pitch("BicepNear", 12 - 52 * up).pitch("ElbowNear", 10 - 46 * up).pitch("HandNear", 4 - 18 * up)
    king.pitch("BicepFar", 20 - 24 * r).pitch("ElbowFar", 40 - 36 * r)
    king.apply()
    a = max(0., t - WAKE - .6)
    for i, o in enumerate(rings):
        q = a - i * .42
        o.location = (0, 8., .03)
        o.scale = (max(.01, 1.6 + q * 4.2), max(.01, 1.6 + q * 4.2), .04)
        power(o.data.materials[0], .9 * exp(-max(0, q) * .9))
        hide(o, q <= 0 or q > 3.4)
    hide(silt.obj, a <= 0)
    silt.update(t, ease(0, .3, a) * (1 - .8 * ease(1.6, 3.2, a)))
    tide(pond, t * (1 + 1.5 * r))
    b = ease(WAKE + .3, WAKE + .8, t)
    for i, (m, lamp) in enumerate(crew):
        m.stand(t, i * 2)
        m.pitch("Head", -6 - 13 * b).pitch("Chest", -3 * b)
        if m.model == "Vanguard":
            m.pitch("BicepFar", 14 - 34 * b).pitch("ElbowFar", 26 - 44 * b).pitch("BicepNear", -14 * b).pitch("ElbowNear", -10 * b)
        if m.model == "Scout":
            m.pitch("BicepNear", -30 * b).pitch("ElbowNear", -22 * b)
        m.cloth(t, i, 1 + b, drag=5 * b)
        m.apply()
        lamp.update(t, i, 1., 1.4 + 2 * b)
    dust.update(t)


shoot("gate", LENGTH, frame)

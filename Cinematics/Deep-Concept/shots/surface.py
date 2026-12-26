"""The surface splits. LAYER=3 opens the Red Fault, LAYER=30 the Origin Wound."""
import os
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

LAYER = int(os.environ.get("LAYER", "3"))
LAST = LAYER == 30
HUE = CORES[LAYER]
s = reset(fog=(.0075, 0x8c86b8, 3, 120), sky=0x1a2140, glow=.5, exposure=.6)
GRASS = paint(0x35513f, .95, top=0x4f7450, under=0x120d10, scale=.7)
SOIL = paint(0x2a1f22, .95, top=0x3d3a33, under=0x080507)
rng = np.random.default_rng(5)


def edge(y):
    """The line the ground breaks along. It runs from the tree to the hero's feet."""
    return .62 * sin(y * .42 + .6) + .36 * sin(y * 1.13) + .2 * sin(y * 2.7 + 1) + .1 * sin(y * 5.9)


halves = []
for side in (-1, 1):
    ys = np.concatenate([np.linspace(-9, 24, 100), np.linspace(25, 95, 40)])
    xs = np.array([0, .12, .4, .9, 1.7, 3, 5, 8, 13, 22, 40, 75])
    verts, faces = [], []
    for y in ys:
        verts.append((side * .1 + edge(y), y, -7.5))
        verts.append((side * .02 + edge(y) + side * .14 * sin(y * 3), y, -2.4))
        for x in xs:
            rise = .16 * sin(x * .7 + y * .4) + .1 * sin(x * 1.9 - y * .8) + .00095 * max(0, x - 6) ** 2 * (2.2 + sin(y * .11))
            verts.append((side * x + edge(y) * exp(-x * .25), y, rise * min(1, x * .7) - .1 * (x == 0) + .02 * max(0, y - 40) * sin(x * .09 + 1)))
    w = len(xs) + 2
    for j in range(len(ys) - 1):
        for i in range(w - 1):
            a = j * w + i
            faces.append((a, a + 1, a + w + 1, a + w) if side < 0 else (a, a + w, a + w + 1, a + 1))
    o = solid("Ground", verts, faces, GRASS)
    o.data.materials.append(SOIL)
    o.data.polygons.foreach_set("material_index", [1 if k % (w - 1) < 2 else 0 for k in range(len(faces))])
    pivot = empty()
    o.parent = pivot
    halves.append((pivot, side))
stone = paint(0x4b5570, .9, top=0x7f8fae, under=0x12141f)
rocks = []
for i in range(70):
    r = random.Random(i)
    side = r.choice((-1, 1))
    y = r.uniform(-5, 40)
    x = side * (r.uniform(1.2, 3) if i < 34 else r.uniform(4, 16))
    k = r.uniform(.12, .42) if i < 34 else r.uniform(.3, 1.3)
    place(boulder(i % 9, stone, level=3), (x + edge(y), y, k * .2), (i, i * 2, 0), k, halves[side > 0][0])
blade = paint(0x5d8a56, .9, bump=0)
for i in range(260):
    r = random.Random(900 + i)
    side = r.choice((-1, 1))
    y, x = r.uniform(-7.5, 14), side * r.uniform(.5, 9)
    h = r.uniform(.25, .6)
    a = r.uniform(0, tau)
    v = [(-.03, 0, 0), (.03, 0, 0), (.02 + .1 * cos(a), .06, h * .6), (.22 * cos(a), .1 * sin(a), h)]
    place(shared(("blade", i % 12), lambda v=v: solid("Blade", v, [(0, 1, 2), (0, 2, 3)], blade).data), (x + edge(y), y, .02), (0, 0, a), 1.4, halves[side > 0][0])

# The world tree, far off, its veins fed by the same light.
BARK = bark(0x3d3336, HUE)
TREE = V((1.5, 74, 0))
root([TREE + V(p) for p in ((0, 0, -3), (.6, 0, 8), (-.8, 0, 20), (.4, 0, 31), (0, 0, 40))], [8.5, 5.2, 4.1, 3.4, 2.4], BARK, 6, .9, 1, 10, 70)
for i in range(9):
    a = tau * i / 9 + .3
    d = V((cos(a), .35 * sin(a), 0))
    z = 24 + (i % 4) * 4
    root([TREE + V((0, 0, z)), TREE + d * 7 + V((0, 0, z + 6)), TREE + d * 15 + V((0, 0, z + 9)), TREE + d * 23 + V((0, 0, z + 8 + i % 3))], [1.9, 1.3, .8, .2], BARK, 3, .5, i, 8, 28)
    root([TREE + V((0, 0, 3)), TREE + d * 8 + V((0, -3, 1.6)), TREE + d * 16 + V((0, -7, .2)), TREE + d * 23 + V((0, -10, -2))], [2.6, 1.6, 1., .3], BARK, 3, .5, 30 + i, 8, 28)
leaf = paint(0x1e3a3c, .95, top=0x35605a, under=0x0a1218, scale=.12)
for i in range(46):
    r = random.Random(50 + i)
    a, d = r.uniform(0, tau), r.uniform(2, 25)
    k = r.uniform(3.4, 6.6)
    place(boulder(i % 9, leaf, level=3), TREE + V((d * cos(a), .4 * d * sin(a), 40 + r.uniform(-5, 9) - d * .28)), (i, i, i), (k * 1.3, k, k * .72))
hill = paint(0x26344a, .95, top=0x36506a, scale=.1)
for i in range(22):
    place(boulder(i % 9, hill, squash=(1, .6, .34), level=4), (-92 + i * 8.8 + (i % 3) * 3, 96 + 8 * (i % 4), -3), (0, 0, i), 13 + 5 * (i % 3))
moon = place(boulder(1, own(emit(0xdfe8ff, 2.2, "moon")), 60, 60., level=4), (-34, 130, 58), size=5.)
stars = Motes(420, ((-120, 135, 16), (120, 150, 110)), 0xffffff, .16, 3., (0, 0, 0), 8, .02)

hot = own(emit(HUE, 0, "wound"))
lava = solid("Wound", [(edge(y) + sx * 3.4, y, -4.4 + .3 * sin(y * 2)) for y in np.linspace(-9, 60, 90) for sx in (-1, 1)], [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(89)], hot)
glow = [light((edge(y), y, -1.5), HUE, 0, .8, shadow=False) for y in (-3, 1.5, 6, 11, 17, 25, 35)]
embers = Motes(420, ((-3.2, -5, -4), (3.2, 32, 14)), HUE, .035, 8., (.1, 0, 2.3), 3, .5)
beams = []
if LAST:
    for i, c in enumerate(CORES.values()):
        m = own(emit(c, 0., f"beam{i}"))
        y = 6 + i * 5.2
        q = curve([(edge(y), y, -5), (edge(y) + .5 * sin(i), y, 8), (lerp(-7, 7, i / 5), y + 10, 26), (TREE.x + lerp(-12, 12, i / 5), 70, 52)], 14)
        beams.append((tube(q, .09, m, 8, closed=False), m))

hero = Figure("Rowan", (-2.5, -2.4, .12), 72, 1., lift=.03)
light((-14, -16, 14), 0xa9c4ff, 2600, 6, "AREA", look=(0, 2, 0))
light((-30, 100, 46), 0x9fb8ff, 1.1, .02, "SUN", look=(0, 0, 0))
rim = light((2, 1.5, .4), HUE, 0, .5)
LENGTH, SPLIT = 6.5, .7


def frame(t):
    o = ease(SPLIT, SPLIT + 2.6, t)
    gap = (1.65 if LAST else 1.2) * (.12 * ease(SPLIT - .15, SPLIT, t) + .88 * o)
    for p, side in halves:
        p.location = (side * gap * .5, 0, .16 * o)
        p.rotation_euler = (0, -side * .035 * o, side * .014 * o)
    live = ease(SPLIT - .2, SPLIT + .4, t)
    beat = 1 + .14 * sin(t * 5.2)
    power(hot, (7. + 9 * exp(-max(0, t - SPLIT) * 1.8)) * live * beat)
    for i, l in enumerate(glow):
        l.data.energy = 900 * live * beat * (1 + .25 * sin(t * 7 + i * 2))
    rim.data.energy = 420 * o * beat
    pulse(BARK, head=lerp(-6, 60, ease(SPLIT + 1.4, LENGTH - .8, t)), lit=26 if LAST else 17, idle=.35, tail=60)
    for i, (b, m) in enumerate(beams):
        k = ease(1.7 + i * .38, 2.5 + i * .38, t)
        power(m, 12 * k)
        b.scale.z = max(.001, k)
    hide(embers.obj, t < SPLIT)
    embers.update(t, live)
    stars.update(t)
    at = V((lerp(-1.2, -.3, ease(0, LENGTH, t)), lerp(-9.2, -10.6, ease(0, LENGTH, t)), lerp(1.75, 3.1, ease(.5, LENGTH, t))))
    camera(at + quake(t, SPLIT, .12, 2.), V((.1, 12, lerp(2.7, 5. if LAST else 4., ease(.5, LENGTH, t)))) + quake(t, SPLIT, .05, 2.), 27)
    hero.pitch("Chest", 0 - 5 * o).pitch("Head", -4 - 7 * o)
    hero.apply()


shoot(f"surface{LAYER}", LENGTH, frame)

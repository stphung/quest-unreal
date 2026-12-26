"""The company's camp, between the roots of the world tree, at the mouth of the shaft.

It is the only place of the Deep under an open sky. Everything here is warm, made
by hand and a little too small for what is under it.
"""
import numpy as np

from . import mason, noise, root, shell, works
from .kit import Clay, Lamp, Model, linear, mix, ramp
from .kit import step as smooth
from .mason import Stuff
from .props import banner, sheet
from .rig import BALL

UP = np.array([0, 0, 1.])
FIRE = (-50., -372.)
# Where the bark keeps a place for each core. Descent.cpp hangs the small ones here.
GEMS = ((168, 238, 146), (166, 174, 214), (172, 226, 286), (174, 144, 350), (180, 204, 416), (190, 138, 488))
TURF = Stuff(0x66793c, 0x7d8a44, rough=.95, line=.12, top=.10, vary=(8, .05, .05))
STONE = Stuff(0x857a6c, 0x8d7f63, vary=(6, .03, .05), line=.34, top=.32)
ROCK = Stuff(0x5a4c44, 0x6a5644, vary=(7, .04, .05), line=.32, top=.30)
WOOL = Stuff(0xcdb27c, rough=.95, line=.2)
YARD = works.YARDS['shallows']


# ── The tree ───────────────────────────────────────────────────────────────
def tree(name):
    """The foot of the world tree. The root of the halls below comes out of it."""
    rng = np.random.default_rng(3)
    made = Model(name)
    clay = Clay((96, -1160, -40), (640, 1180, 780), 5.6)
    body = (np.array([110, -260, -40]), np.array([600, 400, 780]))
    for i in range(3):
        clay.add(lambda p, i=i: root.strand(p, .6, 80, 72, 3, i, 7.5, 9), *body, 1000 * root.BARK + i, 4, pad=0)
    for i in range(5):
        clay.add(lambda p, i=i: root.strand(p, -.8, 140, 19, 5, i, 3.2, 60, 3), *body, 1000 * root.BARK + 10 + i, 10, pad=0)
    cx, cy = root.path(0)
    # It stands on toes as thick as a horse.
    for k, (angle, long, r) in enumerate(((190, 215, 52), (152, 245, 58), (118, 330, 60), (92, 420, 56), (238, 290, 62), (264, 420, 58), (292, 330, 50), (60, 380, 50))):
        a = np.radians(angle)
        u = np.array([np.cos(a), np.sin(a)])
        side = np.array([-u[1], u[0]]) * rng.uniform(-40, 40)
        base = np.array([cx, cy])
        root.limb(clay, rng, [(*(base + u * 60), 260 + rng.uniform(-20, 50)), (*(base + u * 128), 118), (*(base + u * long * .62 + side * .6), 42), (*(base + u * long * .86 + side), 14), (*(base + u * long + side * 1.2), -26)],
                  r, 14, 1000 * root.BARK + 20 + k, 28, 6)
    # Two arms hold the sky off the camp, and come down again on either side of it.
    arms = (((372, -70, 540), (400, -300, 672), (420, -560, 640), (400, -800, 440), (372, -930, 190), (360, -985, -50)),
            ((388, 170, 560), (430, 420, 690), (446, 680, 640), (420, 890, 430), (392, 1000, 170), (384, 1040, -50)))
    for k, line in enumerate(arms):
        root.limb(clay, rng, line, 66, 46, 1000 * root.BARK + 40 + k, 24, 7)
        for j, (dx, dz, r) in enumerate(((-44, 26, 17), (30, 46, 21), (-30, -46, 12))):  # Thinner ones wind along.
            wound = [np.array(q) + (dx * np.cos(i * 1.4 + j), 0, dz * np.cos(i * 1.4 + j) + 14 * np.sin(i * 1.4 + j)) for i, q in enumerate(line)]
            root.limb(clay, rng, wound, r, r * .6, 1000 * root.BARK + 50 + 3 * k + j, 10, 3)
    # Two more as wide as a cart rise beside the shaft. The right one carries the cores.
    root.limb(clay, rng, [(274, 246, -40), (266, 214, 110), (264, 196, 260), (276, 174, 410), (306, 140, 600), (330, 110, 790)], 92, 74, 1000 * root.BARK + 60, 26, 7)
    root.limb(clay, rng, [(290, -176, -40), (276, -136, 130), (284, -96, 320), (316, -40, 560), (340, 0, 790)], 78, 66, 1000 * root.BARK + 61, 26, 7)
    for k, (x, y, z) in enumerate(GEMS):  # A thin twig winds around every place that waits for a core.
        t = np.linspace(0, 2 * np.pi, 10)[:-1]
        ring = [(x + 16 + 5 * np.cos(2 * a), y + 34 * np.cos(a), z + 34 * np.sin(a)) for a in (*t, t[0], t[1])]
        root.limb(clay, rng, ring, 6.5, 5.5, 1000 * root.BARK + 70 + k, 12, 3)
    moss = linear(0x7f9440)

    def shade(p, n, dye, part, edge, cavity):
        # Moss on whatever looks up.
        lie = smooth(.35, .8, n[:, 2]) * smooth(-.15, .35, noise.fbm(p * .018, 3, 8)) * smooth(30, 90, p[:, 2])
        return mix(dye, moss * (.75 + .5 * noise.fbm(p * .07, 2, 4))[:, None], .85 * lie)
    p = made.clay(clay, root.PAINTS, shade=shade, keep=lambda p: (p[:, 2] < 776) & (p[:, 2] > -34))
    a, b, _ = noise.cells(np.stack([p[:, 0] * .016, p[:, 1] * .016, p[:, 2] * .0062], 1) + .25 * noise.fbm(p * .02, 2, 3)[:, None], 12)
    vein = np.clip(1 - (b - a) / .055, 0, 1) ** 1.2 * smooth(.12, .42, noise.fbm(p * .006, 2, 44) + .05) * (np.hypot(p[:, 0] - cx, p[:, 1] - cy) < 235)
    made.parts['ember'] = [(.75 * vein).astype(np.float32)]
    # Garlands and the first gold leaves.
    leaf = [Stuff(c, rough=.8, line=.25, vary=(10, .07, .07), top=.18) for c in (0x7f9a42, 0x98a446, 0xd9a43c)]
    for k in range(26):
        line = arms[k % 2]
        t = rng.uniform(.1, .72) * (len(line) - 1)
        i = int(t)
        hook = np.array(line[i]) + (np.array(line[i + 1]) - line[i]) * (t - i) + (rng.uniform(-60, 0), 0, -38)
        long = rng.uniform(60, 210)
        sway = rng.uniform(-16, 16)
        cord = [hook + (rng.uniform(-3, 3), sway * u * u, -long * u) for u in np.linspace(0, 1, 6)]
        works.tube(made, cord, np.linspace(2.6, .9, 6), leaf[0], rng, sides=4)
        for u in np.arange(0, 1, 13 / long):
            leaves(made, hook + (0, sway * u * u, -long * u), rng, leaf[int(rng.choice(3, p=[.5, .34, .16]))], 2, 9.5)
    return made


def leaves(made, at, rng, stuff, count, size):
    """A few folded leaves around one point."""
    for _ in range(count):
        way = rng.normal(size=3) * (1, 1, .5) + (-.5, 0, -.5)
        way /= np.linalg.norm(way)
        side = np.cross(way, rng.normal(size=3))
        side /= np.linalg.norm(side)
        fold = np.cross(way, side)
        s = size * rng.uniform(.7, 1.3)
        p = np.array([at, at + way * s * .5 + side * s * .38 + fold * s * .12, at + way * s * 1.15, at + way * s * .5 - side * s * .38 + fold * s * .12], np.float32)
        n = fold if fold[0] < 0 else -fold
        tone = stuff.draw(rng)
        dye = stuff.paint(tone, p, np.tile(n, (4, 1)).astype(np.float32), np.array([.1, .7, 1, .5], np.float32), np.array([0, .7, .7, .3], np.float32), np.zeros(4, np.float32), 3)
        made.join([(0, 1, 2), (0, 2, 3)] if n is fold else [(2, 1, 0), (3, 2, 0)], np.zeros((0, 4), int), point=p, normal=n, dye=dye, rough=.8, spec=.2, wear=.4)


# ── The ground ─────────────────────────────────────────────────────────────
def height(x, y):
    """Level along the front, where the cut and the dark behind it reach up to the grass."""
    far = smooth(380., 950., x)
    p = np.stack([np.asarray(x, np.float32).ravel(), np.asarray(y, np.float32).ravel(), np.zeros(np.size(x), np.float32)], 1)
    return (9 * noise.fbm(p * .009, 2, 5) - 3).reshape(np.shape(x)) * smooth(-186, -110, x) + far * (30 * noise.fbm(p * .0042, 2, 9).reshape(np.shape(x)) - 10)


def ground(name):
    rng = np.random.default_rng(7)
    made = Model(name)
    shell.well(made, rng, STONE, Stuff(0x6b5f55, 0x7a6a55, vary=(6, .04, .05), line=.32))
    # Trodden earth between the places where people work, grass everywhere else.
    x, y = np.meshgrid(np.arange(-262, 1000, 13.), np.arange(-1500, 1501, 13.), indexing='ij')
    x = x + rng.uniform(-3, 3, x.shape) * (x > -255)
    y = y + rng.uniform(-3, 3, y.shape)
    z = height(x, y)
    p = np.stack([x, y, z], -1)
    n = np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    trail = np.full(x.shape, 1e9)
    for (ax, ay), (bx, by), wide in (((-60, -230), FIRE, 92), (FIRE, FIRE, 150), (FIRE, (190, -540), 60), ((-60, 220), (120, 440), 84), ((120, 440), (150, 470), 120), ((-120, -160), (-120, 160), 60),
                                     (FIRE, (-150, -800), 54), ((120, 440), (-60, 760), 58)):
        d = np.array([bx - ax, by - ay], float)
        t = np.clip(((x - ax) * d[0] + (y - ay) * d[1]) / max(d @ d, 1), 0, 1)
        trail = np.minimum(trail, np.hypot(x - ax - d[0] * t, y - ay - d[1] * t) - wide)
    flat = p.reshape(-1, 3).astype(np.float32)
    grain, blot = noise.fbm(flat * .035, 3, 3).reshape(x.shape), noise.fbm(flat * .008, 2, 14).reshape(x.shape)
    path = 1 - smooth(-16, 26, trail + 46 * blot + 26 * grain)
    grass = ramp((0x2c3a1c, 0x5d7236, 0x93a04c), (.42 + .55 * grain + .5 * blot).ravel()).reshape(p.shape)
    earth = ramp((0x3a2a22, 0x7a5a42, 0xb08a62), (.46 + .6 * grain + .25 * blot).ravel()).reshape(p.shape)
    dye = mix(grass, earth, path)
    k = np.arange(x.size).reshape(x.shape)
    quads = np.stack([k[:-1, :-1], k[1:, :-1], k[1:, 1:], k[:-1, 1:]], -1).reshape(-1, 4)
    mx, my = x.ravel()[quads].mean(1), y.ravel()[quads].mean(1)
    open_ = (np.hypot(mx - 30, my) < 158) | ((mx < 30) & (np.abs(my) < 158))
    made.join(np.zeros((0, 3), int), quads[~open_], point=flat, normal=n.reshape(-1, 3), dye=dye.reshape(-1, 3), rough=.95, spec=.1, wear=1.)
    # Tufts where nobody walks, thicker in front, where they frame the picture.
    for _ in range(760):
        gx, gy = rng.uniform(-262, 760), rng.uniform(-1250, 1250)
        i, j = int((gx + 262) / 13), int((gy + 1500) / 13)
        if path[min(i, path.shape[0] - 1), j] > .25 or np.hypot(gx - 30, gy) < 190 or (gx < 40 and abs(gy) < 190):
            continue
        tuft(made, (gx, gy, float(height(np.array([gx]), np.array([gy]))[0]) - 1), rng, rng.uniform(13, 27) * (1.25 if gx < -170 else 1))
    for _ in range(46):
        gx, gy = rng.uniform(-240, 700), rng.choice([-1, 1]) * rng.uniform(210, 1150)
        if np.hypot(gx - FIRE[0], gy - FIRE[1]) > 170:
            mason.rock(made, (gx, gy, 2), rng.uniform(9, 26), STONE, rng, cuts=11, bevel=1.8)
    # Flat stones lead from the fire to the shaft and on to the booth.
    for (ax, ay), (bx, by), count in (((-90, -262), (-96, -176), 3), ((-70, 190), (70, 372), 7), ((-190, -120), (-196, 150), 0)):
        for i in range(count):
            t = (i + .5) / count
            q = rng.uniform(24, 34)
            mason.rock(made, (ax + (bx - ax) * t + rng.uniform(-14, 14), ay + (by - ay) * t + rng.uniform(-9, 9), 1), (q, q * rng.uniform(.8, 1.2), 6), STONE, rng, cuts=9, bevel=2)
    # The cut through the ground: turf that hangs over, earth, stones and roots.
    soil = Stuff(0x6a4c38, 0x7a5a40, vary=(6, .04, .05), line=.22, top=.24, rough=.95)
    dark = Stuff(0x15100f, line=0, mottle=0, vary=(0, 0, 0))
    for side in (-1, 1):
        mason.block(made, (-196, side * 830, -82), (8, 668, 76), dark, rng, chips=0, bevel=0, inset=0, grain=0, wonky=(0, 0, 0))
        gy = side * 166.
        while abs(gy) < 1420:
            w = rng.uniform(70, 150)
            for gz, h, stuff in ((-30, 25, soil), (-76, 26, soil if rng.random() < .55 else ROCK), (-122, 24, ROCK)):
                mason.rock(made, (-240 + rng.uniform(-8, 10), gy + side * (w / 2 + rng.uniform(-16, 16)), gz), (36, w * .62, h * 1.3), stuff, rng, cuts=8, lean=(-.55, .2, .2), spin=rng.uniform(-9, 9), hide=((1, 0, 0),),
                           light=1.06 + gz * .003)
            gy += side * w
    for side in (-1, 1):
        u, v = np.meshgrid(np.linspace(166, 1450, 150), np.linspace(0, 1, 6))
        gy = side * u
        q = np.stack([gy.ravel() * .02, v.ravel() * 0, v.ravel() * 0], 1)
        drop = 15 + 15 * np.clip(noise.fbm(q, 3, 21 + side), -.6, 1).reshape(u.shape) + 9 * np.abs(np.sin(u * .11 + 2 * np.sin(u * .023)))
        gx = -262 - 17 * np.sin(np.pi * np.minimum(v * 1.25, 1)) + 5 * v
        gz = height(np.full(u.shape, -255.), gy) + 2 - drop * v ** 1.3
        tone = .62 - .34 * v + .3 * noise.fbm(np.stack([gx.ravel(), gy.ravel(), gz.ravel()], 1) * .05, 2, 5).reshape(u.shape)
        sheet(made, np.stack([gx, gy, gz], -1), dye=ramp((0x24301a, 0x5d7236, 0x9aa850), tone.ravel()).reshape(*u.shape, 3), thick=4.)
    clay = Clay((-310, -1160, -160), (-200, 1160, 0), 4.)
    for _ in range(13):
        gy = rng.choice([-1, 1]) * rng.uniform(210, 1080)
        drift = rng.choice([-1, 1]) * rng.uniform(20, 70)
        root.limb(clay, rng, [(-240, gy - drift * .4, -12), (-279, gy, -30), (-283, gy + drift * .5, -62), (-280, gy + drift * .8, -98), (-262, gy + drift * 1.5, -140)], rng.uniform(4, 8), 2., 1000 * root.BARK, 6, 2)
    made.clay(clay, root.PAINTS)
    return made


def tuft(made, at, rng, size):
    """Five blades of grass that share a foot."""
    p, tris, tone = [], [], []
    base, tip = linear(0x475a26), linear(0xaebc5a if rng.random() < .8 else 0xc4b050)
    for k in range(6):
        a = rng.uniform(0, 2 * np.pi)
        lean = np.array([np.cos(a), np.sin(a), 0]) * size * rng.uniform(.15, .5)
        side = np.array([-np.sin(a) * .3, 1., 0]) * size * .085
        foot = np.array(at) + np.array([np.cos(a), np.sin(a), 0]) * size * .12
        top = size * rng.uniform(.7, 1.15)
        i = len(p)
        p += [foot - side, foot + side, foot + lean * .4 + side * .7 + UP * top * .6, foot + lean * .4 - side * .7 + UP * top * .6, foot + lean + UP * top]
        tone += [0, 0, .6, .6, 1]
        front = np.cross(p[i + 1] - p[i], p[i + 4] - p[i])[0] < 0
        tris += [q if front else q[::-1] for q in ((i, i + 1, i + 2), (i, i + 2, i + 3), (i + 3, i + 2, i + 4))]
    made.join(tris, np.zeros((0, 4), int), point=np.array(p, np.float32), normal=(-.45, 0, .89), dye=mix(np.tile(base, (len(p), 1)), np.tile(tip, (len(p), 1)), np.array(tone)), rough=.9, spec=.12, wear=.3)


# ── The winch ──────────────────────────────────────────────────────────────
def winch(name):
    """Two trestles, one wheel. Everything below hangs from it."""
    rng = np.random.default_rng(11)
    made = Model(name)
    top = 474.
    for s in (-1, 1):
        works.beam(made, (112, s * 196, -6), (56, s * 46, top + 26), 27, 27, YARD.beam, rng)
        works.beam(made, (232, s * 172, -6), (66, s * 40, top + 14), 23, 23, YARD.beam, rng)
        works.beam(made, (90, s * 142, 172), (190, s * 126, 172), 15, 15, YARD.wood, rng)
        works.beam(made, (76, s * 102, 296), (136, s * 90, 296), 13, 13, YARD.wood, rng)
        for x, y, z in ((101, s * 168, 84), (68, s * 78, 388)):  # Iron straps with their nails.
            mason.block(made, (x, y, z), (17, 17, 6), YARD.iron, rng, spin=(0, 0, s * 17), bevel=1.4, inset=0, grain=0, chips=0, hide=())
        for x, y in ((112, s * 196), (232, s * 172)):
            mason.rock(made, (x, y, 5), rng.uniform(24, 30), STONE, rng, cuts=11, bevel=2)
    works.beam(made, (60, -130, 172), (60, 130, 178), 17, 17, YARD.wood, rng)
    # Two wheels: felloes, spokes, a nave of bronze. The rope goes down between them.
    works.beam(made, (52, -112, top), (52, 112, top + 3), 20, 17, YARD.beam, rng)
    n = 10
    for s in (-1, 1):
        cy, x = s * 49., 30.
        for i in range(n):
            a0, a1 = 2 * np.pi * i / n + .025, 2 * np.pi * (i + 1) / n - .025
            for dx in (-7.5, 7.5):
                corners = [(x + dx + w, cy + np.cos(a) * r, top + np.sin(a) * r) for a in (a0, (a0 + a1) / 2, a1) for r in (33, 47) for w in (-3.8, 3.8)]
                mason.hull(made, corners, YARD.wood, rng, bevel=1.8, inset=0, grain=16, hide=((1, 0, 0),))
            if i % 2 == 0:
                works.beam(made, (x, cy, top), (x, cy + np.cos(a0 + .3) * 36, top + np.sin(a0 + .3) * 36), 9, 8, YARD.beam, rng, up=(1, 0, 0))
        t = np.linspace(0, 2 * np.pi, 33)
        works.tube(made, [(x, cy + np.cos(a) * 38, top + np.sin(a) * 38) for a in t], 5.4, YARD.iron, rng, sides=7)
        works.tube(made, [(x + d, cy, top) for d in (-15, 20)], [6, 6], YARD.iron, rng, sides=9)
        nave = Model('')
        mason.lathe(nave, (0, 0, 0), [(13, -4, 0), (14, 6, .5), (11, 10, 1), (7, 11, .4), (6, 15, 1), (0, 17, .4)], YARD.brass, rng, sides=14)
        made.merge(nave, lambda p, m, cy=cy: (np.column_stack([x - 5 - p[:, 2], cy - p[:, 0], top + p[:, 1]]).astype(np.float32), np.column_stack([-m[:, 2], -m[:, 0], m[:, 1]]).astype(np.float32)))
    works.tube(made, [(30, -49 + 41 * np.cos(a), top + 41 * np.sin(a)) for a in np.linspace(.1, 2.2, 12)], 3.4, WOOL, rng, sides=6)
    works.tube(made, [(30, 49 - 41 * np.cos(a), top + 41 * np.sin(a)) for a in np.linspace(.1, 2.2, 12)], 3.4, WOOL, rng, sides=6)
    # A small roof keeps the rain off the wheel.
    ridge, eave = 590., 548.
    for s in (-1, 1):
        works.beam(made, (54, s * 46, top + 14), (54, s * 52, ridge - 30), 13, 13, YARD.beam, rng)
        works.beam(made, (-34, s * 62, eave - 4), (54, s * 58, ridge - 8), 11, 11, YARD.beam, rng)
        works.beam(made, (142, s * 62, eave - 4), (54, s * 58, ridge - 8), 11, 11, YARD.beam, rng)
    works.beam(made, (54, -88, ridge - 8), (54, 88, ridge - 4), 13, 13, YARD.beam, rng)
    works.shingles(made, rng, (-44, -86, eave), (-44, 86, eave), (54, -86, ridge), (54, 86, ridge + 3), YARD.roof, rows=4, wide=27., thick=6.)
    works.shingles(made, rng, (152, 86, eave), (152, -86, eave), (54, 86, ridge), (54, -86, ridge + 3), YARD.roof, rows=4, wide=27., thick=6.)
    # Rope that waits on its drum, and the crank.
    drum = np.array([168, 150, 74.])
    works.tube(made, [drum + (0, -36, 0), drum + (0, 36, 0)], [30, 30], WOOL, rng, sides=16)
    for y in (-38, 38):
        made_wheel = Model('')
        mason.lathe(made_wheel, (0, 0, 0), [(0, -3, 0), (43, -3, 0), (45, 0, .6), (43, 4, 1), (12, 4, .3), (10, 9, 1), (0, 9, 0)], YARD.wood, rng, sides=18)
        s = np.sign(y)
        turn = np.array([[1, 0, 0], [0, 0, s], [0, -s, 0]], np.float32)
        made.merge(made_wheel, lambda p, m: (p @ turn.T + (drum + (0, y, 0)).astype(np.float32), m @ turn.T))
    for i in range(8):
        works.tube(made, [drum + (31 * np.cos(a), -32 + i * 9, 31 * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 15)], 3.6, WOOL, rng, sides=5)
    works.tube(made, [drum + (-14, -14, 26), (72, 96, top - 20), (44, 74, top + 34)], 3.2, WOOL, rng, sides=6)
    # The company's colors.
    banner(made, (28, -122, 392), 58, 170, cloth=(0x3a1016, 0x9a332c, 0xd86a4a), trim=0xe0a850, seed=4)
    works.beam(made, (62, -80, 402), (24, -156, 396), 7, 7, YARD.beam, rng)
    works.lantern(made, (30, 112, 312), YARD, rng, size=1.25)
    works.beam(made, (74, 84, 344), (28, 116, 346), 7, 7, YARD.beam, rng)
    return made


# ── Left of the shaft: the fire, and where people sleep ────────────────────
def cut(made, rng, at, way, r):
    """The sawn end of a log, with its rings."""
    end = Model('')
    rings = [(r * q, .5 + .5 * (1 - q), k % 2 * .9) for k, q in enumerate((1, .9, .74, .6, .44, .3, .14, 0))]
    mason.lathe(end, (0, 0, 0), [(r * 1.02, -1, 0), *rings], Stuff(0xc8a06a, 0x8a5e38, line=.55, rough=.85, wear=.5), rng, sides=14)
    way = np.asarray(way, float) / np.linalg.norm(way)
    side = np.cross((0, 0, 1.), way)
    side /= np.linalg.norm(side)
    turn = np.stack([side, np.cross(way, side), way], 1).astype(np.float32)
    made.merge(end, lambda p, m: (p @ turn.T + np.asarray(at, np.float32), m @ turn.T))


def tent(made, rng, at, cloth, hem, *, half=112., deep=92., high=176.):
    """A ridge tent. Its flaps are tied back and somebody left a lamp on."""
    x0, y0, z0 = at
    for s in (-1, 1):
        u, v = np.meshgrid(np.linspace(-1, 1, 20), np.linspace(1, 0, 18))
        sag = 11 * np.sin(np.pi * v) * (1 - .4 * u * u)
        x = x0 + u * (deep + 5 * np.sin(v * 3))
        y = y0 + s * (half * (1 - v) + 4) + s * -sag * .4
        z = z0 + 3 + high * v - sag + 3 * np.sin(u * 9) * (1 - v)
        light = .54 + .20 * v + .12 * np.cos(u * 11) * (1 - v) + .10 * noise.fbm(np.stack([x.ravel(), y.ravel(), z.ravel()], 1) * .03, 2, 6).reshape(u.shape)
        dye = ramp(cloth, light.ravel()).reshape(*u.shape, 3)
        edge = v < .085
        dye = np.where(edge[..., None], ramp(hem, light.ravel()).reshape(*u.shape, 3), dye)
        patch = (np.abs(u - .35 * s) < .16) & (np.abs(v - .42) < .12)
        dye = np.where(patch[..., None], ramp(hem, light.ravel()).reshape(*u.shape, 3) * .85, dye)
        g = np.stack([x, y, z], -1)
        sheet(made, g, dye=dye, thick=3.)
        # The flap of this side, gathered like a curtain.
        u, v = np.meshgrid(np.linspace(0, 1, 12), np.linspace(1, 0, 16))
        out = half * (1 - v) + 3
        in_ = np.where(v < .38, half * .56 - 12 * np.sin(np.pi * v / .38), (half * .56) * np.clip((1 - v) / .62, 0, 1) ** .8)
        yy = y0 + s * (out + (in_ - out) * u)
        xx = x0 - deep - 7 - 7 * np.sin(u * 13) * (1 - v) * (.4 + u)
        light = .50 + .22 * np.cos(u * 13) * (1 - v) + .16 * v
        dye = ramp(cloth, light.ravel()).reshape(*u.shape, 3)
        dye = np.where((u > .86)[..., None], ramp(hem, light.ravel()).reshape(*u.shape, 3), dye)
        sheet(made, np.stack([xx, yy, z0 + 4 + high * v], -1), dye=dye, thick=2.6)
        works.tube(made, [(x0 - deep - 14, y0 + s * half * .60, z0 + high * .38), (x0 - deep - 20, y0 + s * half * .50, z0 + high * .36)], [5, 5], WOOL, rng, sides=6)
        for x in (x0 - deep + 4, x0, x0 + deep - 4):
            works.tube(made, [(x, y0 + s * half * .52, z0 + high * .46), (x - 8, y0 + s * (half + 52), z0 + 6)], 1.5, WOOL, rng, sides=5)
            works.beam(made, (x - 6, y0 + s * (half + 48), z0 + 18), (x - 10, y0 + s * (half + 56), z0 - 8), 6, 6, YARD.beam, rng)
    works.beam(made, (x0 - deep - 4, y0, z0), (x0 - deep - 4, y0 + 2, z0 + high + 26), 9, 9, YARD.beam, rng)
    works.beam(made, (x0 - deep - 20, y0, z0 + high), (x0 + deep + 12, y0, z0 + high), 8, 8, YARD.beam, rng)
    mason.lathe(made, (x0 - deep - 4, y0 + 2, z0 + high + 24), [(0, 0, 0), (6, 2, 0), (7.4, 8, .4), (4, 14, 1), (0, 17, 0)], YARD.brass, rng, sides=9)
    # Dark cloth at the back, a lamp, and two beds.
    mason.hull(made, [(x0 + deep - 9 + d, y0 + y, z0 + z) for d in (0, 4) for y, z in ((-half * .96, 0), (half * .96, 0), (0, high * .95))], Stuff(0xd08a48, line=0, rough=.95, glow=.30, vary=(4, .05, .05)), rng, bevel=0, inset=0, grain=30, hide=())
    works.lantern(made, (x0 - deep + 30, y0, z0 + high - 44), YARD, rng, size=.95)
    for s, c in ((-1, 0x4a7a86), (1, 0x8a5a3a)):
        roll(made, rng, (x0 - 6, y0 + s * half * .46, z0 + 13), 96, 13, c)
        mason.block(made, (x0 + 46, y0 + s * half * .46, z0 + 20), (12, 20, 8), Stuff(0xd8c8a4, rough=.95, line=.15), rng, bevel=4, inset=0, grain=12, chips=0)


def roll(made, rng, at, long, r, color):
    x, y, z = at
    wool = Stuff(color, rough=.95, line=.2, top=.2)
    works.tube(made, [(x - long / 2, y, z), (x - long / 2 + 5, y, z), (x, y, z - 1), (x + long / 2, y, z)], [r * .8, r, r * 1.05, r], wool, rng, sides=12)


def hearth(name):
    rng = np.random.default_rng(21)
    made = Model(name)
    fx, fy = FIRE
    n = 12
    for i in range(n):
        a = 2 * np.pi * (i + rng.uniform(-.2, .2)) / n
        mason.rock(made, (fx + np.cos(a) * 52, fy + np.sin(a) * 52, 5), (rng.uniform(13, 18), rng.uniform(13, 18), rng.uniform(11, 16)), STONE, rng, cuts=11, bevel=2)
    ash = Stuff(0x2a2426, rough=.98, line=0)
    mason.lathe(made, (fx, fy, 0), [(48, 1, 0), (32, 5, 0), (0, 9, 0)], ash, rng, sides=14)
    coal, hot = Stuff(0x2c1c18, line=.3), Stuff(0xff7a26, glow=1.9, rough=1, line=0, top=0, wear=0, vary=(8, .04, .05))
    for i in range(6):
        a = 2 * np.pi * i / 6 + .3
        works.beam(made, (fx + np.cos(a) * 42, fy + np.sin(a) * 42, 6), (fx + np.cos(a) * 3, fy + np.sin(a) * 3, 40), 11, 11, coal if i % 2 else YARD.beam, rng)
    for i in range(13):
        a, q = rng.uniform(0, 2 * np.pi), rng.uniform(0, 28)
        mason.rock(made, (fx + np.cos(a) * q, fy + np.sin(a) * q, 9), rng.uniform(4, 8), hot, rng, cuts=8, bevel=.8)
    # A tripod with the pot that never gets empty.
    top = np.array([fx + 4, fy, 232.])
    for a in (.5, 2.6, 4.6):
        works.beam(made, (fx + np.cos(a) * 92, fy + np.sin(a) * 92, -4), top + (rng.uniform(-6, 6), rng.uniform(-6, 6), 12), 8, 8, YARD.wood, rng)
    works.tube(made, [top + (0, 0, z) for z in (-6, 0, 6)], [12, 13, 12], WOOL, rng, sides=9)
    works.chain(made, top - (0, 0, 6), top - (0, 0, 60), YARD.iron, rng, link=13, thick=1.7)
    pot = top - (0, 0, 112)
    mason.lathe(made, pot, [(0, 0, 0), (15, 1, 0), (27, 10, 0), (31, 23, .1), (27, 36, .2), (25, 40, .6), (29, 43, 1), (26, 45, .6), (22, 41, 0)], YARD.iron, rng, sides=20)
    mason.lathe(made, pot + (0, 0, 38), [(25, 0, 0), (0, 1.5, 0)], Stuff(0xb8743a, rough=.4, line=0), rng, sides=16)
    works.tube(made, [pot + (0, np.cos(a) * 27, 40 + np.sin(a) * 22) for a in np.linspace(0, np.pi, 11)], 1.8, YARD.iron, rng, sides=5)
    works.beam(made, pot + (-8, 6, 36), pot + (-26, 22, 76), 5, 3.4, YARD.wood, rng)
    # Logs to sit on, a stump with an axe, and what is left of supper.
    for x, y, yaw, long in ((50, -454, 88, 104), (48, -292, 97, 92), (-132, -500, 42, 92)):
        c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
        works.tube(made, [(x + c * long * t, y + s * long * t, 15) for t in (-.5, -.49, 0, .49, .5)], [13, 16, 17, 16, 13], YARD.beam, rng, sides=11)
        for t in (-.506, .506):
            cut(made, rng, (x + c * long * t, y + s * long * t, 15), (c * t, s * t, 0), 13)
    mason.lathe(made, (-128, -640, 0), [(27, -4, 0), (24, 6, 0), (22, 34, .3), (20, 36, 1), (0, 36.5, 0)], YARD.beam, rng, sides=12)
    works.beam(made, (-128, -636, 40), (-150, -596, 80), 5, 4, YARD.wood, rng)
    mason.hull(made, [(-130 + d, -640 + y, 34 + z) for d in (-2.5, 2.5) for y, z in ((-9, 2), (9, 2), (-15, 24), (12, 20))], YARD.iron, rng, bevel=1, inset=0, grain=0, hide=())
    for i in range(11):
        r, c = divmod(i, 4)
        works.tube(made, [(150 + rng.uniform(-3, 3), -770 + c * 21 + (r % 2) * 10, 9 + r * 17), (226, -770 + c * 21 + (r % 2) * 10, 9 + r * 17)], [9.5, 9.5], YARD.beam, rng, sides=8)
        cut(made, rng, (147, -770 + c * 21 + (r % 2) * 10, 9 + r * 17), (-1, 0, 0), 9.6)
    canvas, red = (0x5a4630, 0xc4a472, 0xf0dcae), (0x3a1014, 0x93322b, 0xcf6448)
    tent(made, rng, (318, -650, 0), canvas, red)
    tent(made, rng, (420, -392, 4), red, canvas, half=98, deep=80, high=158)
    works.barrel(made, (196, -520, 0), 23, YARD, rng)
    works.sack(made, (160, -498, 0), 19, rng)
    works.crate(made, (214, -846, 0), 25, YARD, rng, yaw=14)
    works.crate(made, (222, -842, 50), 19, YARD, rng, yaw=-12)
    works.sack(made, (186, -884, 0), 20, rng, color=0xa58a72)
    works.beam(made, (150, -934, -4), (150, -930, 414), 12, 12, YARD.beam, rng)
    a, b = np.array([150, -930, 402.]), np.array([60, -112, 396.])
    works.tube(made, [a + (b - a) * t - UP * 66 * np.sin(np.pi * t) for t in np.linspace(0, 1, 31)], 1.9, WOOL, rng, sides=5)
    works.beam(made, (120, -905, -4), (120, -900, 196), 10, 10, YARD.beam, rng)
    works.lantern(made, (92, -884, 158), YARD, rng, size=1.15)
    works.beam(made, (120, -902, 188), (90, -882, 190), 6, 6, YARD.beam, rng)
    return made


# ── Right of the shaft: who wants to go down? ──────────────────────────────
def booth(name):
    rng = np.random.default_rng(31)
    made = Model(name)
    bx, by = 300., 470.
    # A stout little hall, open to the front, with a shingled roof and a striped awning.
    for s in (-1, 1):
        works.beam(made, (bx - 96, by + s * 186, -4), (bx - 96, by + s * 186, 262), 19, 19, YARD.beam, rng)
        works.beam(made, (bx + 88, by + s * 186, -4), (bx + 88, by + s * 186, 306), 19, 19, YARD.beam, rng)
        works.beam(made, (bx - 110, by + s * 186, 256), (bx + 104, by + s * 186, 308), 15, 15, YARD.beam, rng)
        works.beam(made, (bx - 96, by + s * 182, 196), (bx - 96, by + s * 126, 252), 11, 11, YARD.wood, rng)
        for z in (52, 108):
            works.beam(made, (bx - 92, by + s * 188, z), (bx + 88, by + s * 188, z), 11, 9, YARD.wood, rng)
    works.beam(made, (bx - 98, by - 214, 262), (bx - 98, by + 214, 264), 18, 16, YARD.beam, rng)
    works.beam(made, (bx + 92, by - 210, 310), (bx + 92, by + 210, 312), 16, 15, YARD.beam, rng)
    works.shingles(made, rng, (bx - 134, by - 216, 262), (bx - 134, by + 216, 264), (bx + 112, by - 212, 330), (bx + 112, by + 212, 333), YARD.roof, rows=7, wide=34., thick=8.)
    # The board, thick with paper. Somebody is always hiring.
    for i in range(12):
        y = by - 164 + i * 29.6
        works.beam(made, (bx + 82, y, 8), (bx + 82, y + rng.uniform(-1, 1), 296), 28.6, 7, YARD.wood, rng, up=(1, 0, 0), hide=((1, 0, 0),))
    paper = Stuff(0xe6d3a6, 0xd8b88a, rough=.95, line=.30, vary=(5, .05, .05), often=.3)
    ink = Stuff(0x4a3a30, rough=1, line=0, mottle=0)
    seal = Stuff(0xb03a2e, rough=.5, line=.4)
    for i in range(13):
        y, z = by - 138 + (i % 5) * 66 + rng.uniform(-9, 9), 118 + (i // 5) * 62 + rng.uniform(-7, 7)
        w, h, tilt = rng.uniform(17, 26), rng.uniform(22, 29), rng.uniform(-9, 9)
        mason.block(made, (bx + 75 - .6 * (i % 3), y, z), (1.1, w, h), paper, rng, spin=(0, 0, tilt), bevel=.5, inset=0, grain=14, chips=0)
        c, s = np.cos(np.radians(tilt)), np.sin(np.radians(tilt))
        # A face, or a few lines of writing.
        if i % 3 == 0:
            head = Model('')
            mason.lathe(head, (0, 0, 0), [(w * .42, 0, 0), (0, 1.2, 0)], ink, rng, sides=11)
            made.merge(head, lambda p, m, y=y, z=z: (np.column_stack([bx + 73.2 - p[:, 2] * .4, y - p[:, 0], z + 5 + p[:, 1] * 1.15]).astype(np.float32), np.tile((-1., 0, 0), (len(p), 1)).astype(np.float32)))
        for k in range(2 if i % 3 == 0 else 5):
            dz = -h * .62 - k * 5 if i % 3 == 0 else h * .55 - k * h * .26
            long = w * rng.uniform(.45, .72)
            works.tube(made, [(bx + 73, y - long * c - dz * s, z + dz * c - long * s), (bx + 73, y + long * c - dz * s, z + dz * c + long * s)], .95, ink, rng, sides=4)
        mason.lathe(made, (bx + 72, y - h * .9 * s, z + h * .9 * c), [(0, -2.4, 0), (2.8, 0, .4), (0, 2.6, 0)], seal, rng, sides=7)
    # A table with the ledger, a bell, ink, and a small heap of marks.
    for s in (-1, 1):
        works.beam(made, (bx - 60, by + s * 92, -2), (bx - 60, by + s * 88, 82), 13, 13, YARD.beam, rng)
        works.beam(made, (bx - 4, by + s * 92, -2), (bx - 4, by + s * 88, 82), 13, 13, YARD.beam, rng)
    for k in range(3):
        works.beam(made, (bx - 60 + k * 27, by - 116, 88), (bx - 60 + k * 27, by + 116, 88), 26, 9, YARD.wood, rng)
    works.beam(made, (bx - 62, by - 88, 30), (bx - 62, by + 88, 32), 11, 9, YARD.wood, rng, up=(1, 0, 0))
    for s in (-1, 1):
        mason.block(made, (bx - 40, by + s * 17, 97), (15, 16.5, 3), paper, rng, spin=(0, 0, s * -7), bevel=1, inset=0, grain=10, chips=0)
    mason.block(made, (bx - 40, by, 93.6), (17, 36, 1.4), Stuff(0x7a2f28, line=.4), rng, bevel=.6, inset=0, grain=0, chips=0)
    mason.lathe(made, (bx - 52, by + 74, 93), [(10, 0, 0), (9, 4, .4), (7, 10, 0), (3, 14, .6), (2, 18, 0), (3, 20, 1), (0, 22, 0)], YARD.brass, rng, sides=13)
    mason.lathe(made, (bx - 50, by - 52, 93), [(6, 0, 0), (7, 4, 0), (4, 9, .5), (4.6, 11, 1), (0, 10.4, 0)], YARD.iron, rng, sides=10)
    works.tube(made, [(bx - 50, by - 52, 100), (bx - 46, by - 46, 116), (bx - 44, by - 39, 130)], [.9, 2.8, .6], paper, rng, sides=5)
    for _ in range(26):
        a, q = rng.uniform(0, 2 * np.pi), rng.uniform(0, 15)
        mason.lathe(made, (bx - 52 + np.cos(a) * q * .8, by - 86 + np.sin(a) * q, 93 + max(0, 8 - q * .6) * rng.uniform(.2, 1)), [(4, 0, 0), (4.2, .9, 1), (0, 1.1, 0)], YARD.brass, rng, sides=8)
    for y in (-150, 150):
        works.lantern(made, (bx - 112, by + y, 214), YARD, rng, size=1.2)
        works.beam(made, (bx - 98, by + y, 252), (bx - 116, by + y, 246), 6, 6, YARD.beam, rng)
    # The sign: three swords and a way down.
    mason.hull(made, [(bx - 130 + d, by + y, 300 + z) for d in (0, 8) for y, z in ((-74, -30), (74, -30), (-82, 0), (82, 0), (-62, 34), (62, 34))], YARD.wood, rng, bevel=3, inset=3, grain=22, hide=())
    mason.hull(made, [(bx - 133 + d, by + y, 302 + z) for d in (0, 5) for y, z in ((-5, 22), (5, 22), (-5, -2), (5, -2))], YARD.brass, rng, bevel=1, inset=0, grain=0, hide=())
    mason.hull(made, [(bx - 133 + d, by + y, 302 + z) for d in (0, 5) for y, z in ((-17, 0), (17, 0), (0, -22))], YARD.brass, rng, bevel=1, inset=0, grain=0, hide=())
    for s in (-1, 1):
        works.tube(made, [(bx - 132, by + s * 32, 284), (bx - 132, by + s * 58, 318)], [3, 1.4], YARD.iron, rng, sides=5)
        works.tube(made, [(bx - 132, by + s * 34, 294), (bx - 132, by + s * 43, 288)], [2, 2], YARD.brass, rng, sides=5)
    # What a new hire needs: a rack with shields and spears, a dummy that has had better days.
    works.beam(made, (120, 740, -4), (120, 742, 122), 11, 11, YARD.beam, rng)
    works.beam(made, (120, 880, -4), (120, 878, 122), 11, 11, YARD.beam, rng)
    works.beam(made, (118, 728, 108), (118, 892, 110), 10, 10, YARD.wood, rng)
    for k in range(4):
        y = 756 + k * 34
        works.beam(made, (100, y, -2), (124, y + 4, 206), 5, 5, YARD.wood, rng)
        mason.hull(made, [(124.6 + d, y + 4 + w, 204 + z) for d in (-1.6, 1.6) for w, z in ((-3, 0), (3, 0), (-7, 10), (7, 10), (0, 34))], YARD.iron, rng, bevel=.7, inset=0, grain=0, hide=())
    for y, c in ((772, 0x9a332c), (846, 0x3f6f86)):
        shield = Model('')
        mason.lathe(shield, (0, 0, 0), [(33, -3, 0), (35, 0, .5), (33, 4, 1), (30, 4.4, 0), (12, 8, 0), (10.4, 9, .4), (9, 13, 1), (0, 15, 0)], Stuff(c, line=.5, rough=.7), rng, sides=22)
        lean = np.radians(14)
        turn = np.array([[0, np.sin(lean), -np.cos(lean)], [-1, 0, 0], [0, np.cos(lean), np.sin(lean)]], np.float32)
        made.merge(shield, lambda p, m, y=y: (p @ turn.T + np.array([86, y, 36], np.float32), m @ turn.T))
    # The brazier warms whoever waits.
    zx, zy = 120., 252.
    for a in (.4, 2.5, 4.6):
        works.beam(made, (zx + np.cos(a) * 27, zy + np.sin(a) * 27, -2), (zx - np.cos(a) * 9, zy - np.sin(a) * 9, 96), 6, 6, YARD.iron, rng)
    mason.lathe(made, (zx, zy, 78), [(9, 0, 0), (22, 8, 0), (28, 20, .2), (30, 27, 1), (26, 27, .4), (20, 18, 0), (0, 16, 0)], YARD.iron, rng, sides=14)
    hot = Stuff(0xff8a30, glow=2.0, rough=1, line=0, top=0, wear=0, vary=(8, .04, .05))
    for _ in range(12):
        a, q = rng.uniform(0, 2 * np.pi), rng.uniform(0, 19)
        mason.rock(made, (zx + np.cos(a) * q, zy + np.sin(a) * q, 98), rng.uniform(4, 8), hot, rng, cuts=8, bevel=.8)
    works.barrel(made, (176, 356, 0), 25, YARD, rng)
    works.barrel(made, (226, 330, 0), 22, YARD, rng)
    works.crate(made, (214, 700, 0), 27, YARD, rng, yaw=-9)
    works.crate(made, (270, 712, 0), 24, YARD, rng, yaw=12)
    works.crate(made, (238, 704, 54), 20, YARD, rng, yaw=22)
    works.sack(made, (160, 700, 0), 19, rng)
    return made


# ── Beyond the camp ────────────────────────────────────────────────────────
def far(name):
    """Dusk over the overworld: the last sky that the company sees for a while."""
    rng = np.random.default_rng(41)
    made = Model(name)

    def layer(x, y0, y1, cols, rows, low, top, dye, glow, lift=0.):
        """A painted flat. `top(y)` is its outline and `dye(y, t)` its colors."""
        u, v = np.meshgrid(np.linspace(y0, y1, cols), np.linspace(0, 1, rows))
        high = top(u)
        z = low + (high - low) * v
        p = np.stack([np.full(u.shape, x) + lift * v, u, z], -1)
        k = np.arange(u.size).reshape(u.shape)
        quads = np.stack([k[:-1, :-1], k[1:, :-1], k[1:, 1:], k[:-1, 1:]], -1).reshape(-1, 4)
        made.join(np.zeros((0, 3), int), quads, point=p.reshape(-1, 3), normal=(-1, 0, 0), dye=dye(p.reshape(-1, 3), v.ravel()), rough=1., spec=0., wear=0., glow=glow)

    def fbm(y, scale, octaves, seed):
        y = np.asarray(y, np.float32)
        return noise.fbm(np.stack([y.ravel() * scale, y.ravel() * 0 + seed, y.ravel() * 0], 1), octaves, seed).reshape(y.shape)
    moon = np.array([1430., 640., 500.])

    def sky(p, t):
        # Embers at the edge of the world, then rose, violet and the first blue of night.
        stops = [linear(c) for c in (0xffb870, 0xf08a68, 0xb0607e, 0x5c4a86, 0x2c3468, 0x181f48)]
        h = np.clip((p[:, 2] - 40) / 860, 0, 1) ** .8 * (len(stops) - 1)
        i = np.minimum(h.astype(int), len(stops) - 2)
        c = np.stack(stops)[i] + (np.stack(stops)[i + 1] - np.stack(stops)[i]) * (h - i)[:, None]
        q = np.stack([p[:, 1] * .0016, p[:, 2] * .0075, p[:, 1] * 0], 1)
        cloud = smooth(.02, .42, noise.fbm(q + .4 * noise.fbm(q * 2.1, 2, 5)[:, None], 4, 17)) * smooth(130, 260, p[:, 2]) * (1 - .6 * smooth(520, 860, p[:, 2]))
        lit = noise.fbm(q + np.array([0, -.10, 0], np.float32), 4, 17)
        c = mix(c, mix(np.tile(linear(0x5a4478), (len(p), 1)), np.tile(linear(0xffa67a), (len(p), 1)), np.clip(.5 - 1.4 * lit, 0, 1)), .62 * cloud)
        d = np.linalg.norm(p[:, 1:] - moon[1:], axis=1)
        c = c + np.outer(np.exp(-d / 105) * .30 + np.exp(-d / 330) * .10, linear(0xcfdcff))
        return np.clip(c, 0, 1)
    layer(1520, -2600, 2600, 150, 46, -160, lambda y: np.full(y.shape, 1150.), sky, .58)
    disc = Model('')
    a = np.linspace(0, 2 * np.pi, 41)[:-1]
    for r0, r1 in ((0, 26), (26, 50), (50, 62)):
        p = np.concatenate([np.stack([a * 0, r * np.cos(a), r * np.sin(a)], 1) for r in (max(r0, .5), r1)])
        k = np.arange(40)
        quads = np.stack([k, (k + 1) % 40, (k + 1) % 40 + 40, k + 40], 1)
        sea = np.clip(.5 + 1.2 * noise.fbm(p * .03 + 3, 3, 8), 0, 1)
        disc.join(np.zeros((0, 3), int), quads, point=p + moon, normal=(-1, 0, 0), dye=mix(np.tile(linear(0xf4f2ff), (80, 1)), np.tile(linear(0xaab4e0), (80, 1)), sea), rough=1., spec=0., wear=0., glow=1.05)
    made.merge(disc)
    for _ in range(90):
        y, z = rng.uniform(-1700, 1700), rng.uniform(430, 1050)
        if np.hypot(y - moon[1], z - moon[2]) < 130:
            continue
        s = rng.uniform(1.6, 4.2)
        made.join([(0, 1, 2), (0, 2, 3)], np.zeros((0, 4), int), point=np.array([(1500, y - s, z), (1500, y, z - s), (1500, y + s, z), (1500, y, z + s)]), normal=(-1, 0, 0), dye=linear(0xe8eeff), rough=1., spec=0., wear=0., glow=rng.uniform(.5, 1.5))

    def peaks(seed, scale, high, base):
        return lambda y: base + high * np.abs(1 - 2 * np.abs(np.mod(y * scale + .8 * fbm(y, scale * 1.3, 2, seed), 1) - .5)) ** 1.25 + 26 * fbm(y, .014, 3, seed + 1)

    def slope(dark, light, warm=0.):
        def dye(p, t):
            n = noise.fbm(p * np.array([1, .012, .02], np.float32), 3, 9)
            side = np.clip(.5 + .8 * noise.fbm(p * np.array([0, .006, .003], np.float32) + 7, 2, 31), 0, 1)
            c = mix(np.tile(linear(dark), (len(p), 1)), np.tile(linear(light), (len(p), 1)), np.clip(.25 + .55 * side + .3 * n, 0, 1))
            return np.clip(mix(c, np.tile(linear(0xf0946e), (len(p), 1)), warm * (1 - t) ** 1.5), 0, 1)
        return dye
    layer(1440, -2500, 2500, 260, 12, -160, peaks(3, .00105, 330, 210), slope(0x4a4076, 0x9a7096, .55), .34)
    layer(1360, -2400, 2400, 260, 12, -160, peaks(8, .0016, 210, 130), slope(0x33336a, 0x6a5688, .45), .26)
    layer(1270, -2300, 2300, 200, 9, -160, lambda y: 118 + 60 * np.sin(y * .0021 + 2) + 30 * fbm(y, .006, 3, 6), slope(0x26325a, 0x465a72, .25), .20)
    # Firs along the last hill, and the lights of a village that the company left this morning.
    for k in range(120):
        y = -1900 + k * 32 + rng.uniform(-12, 12)
        z = 96 + 60 * np.sin(y * .0021 + 2) + 30 * float(fbm(np.array([y]), .006, 3, 6)[0])
        h = rng.uniform(34, 74)
        for j in range(3):
            w, b = h * (.30 - .07 * j), z + h * .26 * j
            made.join([(0, 1, 2)], np.zeros((0, 4), int), point=np.array([(1262, y - w, b), (1262, y + w, b), (1262, y, b + h * .52)]), normal=(-1, 0, 0),
                      dye=np.array([linear(0x1c2848), linear(0x1c2848), linear(0x3a4a66)]), rough=1., spec=0., wear=0., glow=.18)
    for y, z in ((-560, 84), (-538, 92), (-520, 80), (-498, 88), (-586, 76), (-470, 82)):
        for w, h, c, g, x in ((13, 16, 0x1c2040, .2, 1258), (3.2, 4, 0xffc060, 2.4, 1255)):
            made.join([(0, 1, 2), (0, 2, 3)], np.zeros((0, 4), int), point=np.array([(x, y - w, z - h), (x, y + w, z - h), (x, y + w * .8, z + h * .4), (x, y - w * .8, z + h * .4)]), normal=(-1, 0, 0), dye=linear(c), rough=1., spec=0.,
                      wear=0., glow=g)
        made.join([(0, 1, 2)], np.zeros((0, 4), int), point=np.array([(1257, y - 17, z + 5), (1257, y + 17, z + 5), (1257, y, z + 22)]), normal=(-1, 0, 0), dye=linear(0x3a2848), rough=1., spec=0., wear=0., glow=.3)
    # A lake lies in the valley. It keeps the last light, and the moon has a road on it.
    def lake(p, t):
        far_ = np.clip((p[:, 2] + 40) / 104, 0, 1)
        c = np.stack([linear(q) for q in (0x20244e, 0x4a4076, 0x9a6284, 0xe09a86)])
        h = far_ * 2.999
        i = h.astype(int)
        base = c[i] + (c[np.minimum(i + 1, 3)] - c[i]) * (h - i)[:, None]
        q = np.stack([p[:, 1] * .0042, p[:, 2] * .13, p[:, 1] * 0], 1)
        streak = noise.fbm(q, 3, 23)
        base = mix(base, np.tile(linear(0x2a2c5c), (len(p), 1)), .55 * smooth(.05, .3, streak))
        base = mix(base, np.tile(linear(0xffc0a0), (len(p), 1)), .45 * smooth(.08, .34, -streak) * far_)
        road = np.exp(-(((p[:, 1] - moon[1] * .84) / (34 + 60 * (1 - far_))) ** 2)) * smooth(-.12, .22, noise.fbm(q * np.array([3, 1.6, 1], np.float32), 2, 29))
        return np.clip(mix(base, np.tile(linear(0xe6e4ff), (len(p), 1)), .9 * road), 0, 1)
    layer(1215, -2300, 2300, 460, 30, -60, lambda y: np.full(y.shape, 64.), lake, .42)
    layer(1212, -2300, 2300, 200, 4, 58, lambda y: 74 + 10 * fbm(y, .006, 2, 12), lambda p, t: mix(np.tile(linear(0xe8a896), (len(p), 1)), np.tile(linear(0x6a5a88), (len(p), 1)), t), .24)
    # The near shore, with its own trees.
    shore = lambda y: 4 + 26 * fbm(y, .0036, 3, 51) + 14 * np.cos(np.asarray(y) * .0029 + .6)
    layer(1120, -2200, 2200, 260, 5, -170, shore, slope(0x141c30, 0x2c3c4c, .06), .10)
    for y, h in ((-905, 150), (-868, 118), (-830, 168), (-300, 96), (-262, 128), (212, 112), (742, 134), (786, 176), (828, 122), (990, 150), (-1100, 140)):
        z = float(shore(np.array([float(y)]))[0]) - 6
        for j in range(5):
            w, b = h * (.25 - .042 * j) * rng.uniform(.9, 1.1), z + h * (.10 + .165 * j)
            made.join([(0, 1, 2), (0, 2, 3)], np.zeros((0, 4), int), point=np.array([(1112 - j, y - w, b - h * .03), (1112 - j, y, b + h * .02), (1112 - j, y + w, b - h * .03), (1112 - j, y, b + h * .30)])[[0, 1, 2, 3]], normal=(-1, 0, 0),
                      dye=np.array([linear(0x141f34), linear(0x101a2c), linear(0x223248), linear(0x2c4256)]), rough=1., spec=0., wear=0., glow=.12)
        made.join([(0, 1, 2), (0, 2, 3)], np.zeros((0, 4), int), point=np.array([(1114, y - 3, z - 8), (1114, y + 3, z - 8), (1114, y + 2, z + h * .3), (1114, y - 2, z + h * .3)]), normal=(-1, 0, 0), dye=linear(0x241c2c), rough=1., spec=0., wear=0., glow=.1)
    return made


def flame(name):
    """The camp fire: five tongues, each with its own bend. The game turns and stretches three of these."""
    made = Model(name)
    clay = Clay((-34, -46, -12), (34, 46, 116), 2.1)
    for i, (x, y, tall, r, lean) in enumerate(((0, 1, 108, 17, .10), (-5, -18, 62, 12, -.26), (4, 19, 74, 12.5, .24), (-12, 7, 44, 10, .06), (7, -9, 86, 12, -.12))):
        def tongue(p, x=x, y=y, tall=tall, r=r, lean=lean, i=i):
            z = p[..., 2] / tall
            t = np.clip(z, 0, 1)
            bend = lean * tall * t ** 1.6 + 6.5 * np.sin(t * 6.2 + i * 1.9) * t
            w = r * 1.75 * np.sqrt(t + .05) * (1 - t) ** .82
            return np.maximum(np.hypot(p[..., 0] - x * (1 - .6 * t), p[..., 1] - y - bend) - w, np.maximum(-z, z - 1) * tall * .5) * .62
        clay.add(tongue, clay.low, clay.low + clay.dims * clay.voxel, 0, 3 if i else 0)

    def shade(p, n, dye, *_):
        # Pale and hot where it is thick and low, deep orange at the rim and the tips.
        t = np.clip(smooth(4, 88, p[:, 2]) * .95 + .75 * (1 - np.abs(n[:, 0])) ** 1.4 - .06, 0, 1) * 2.999
        c = np.stack([linear(q) for q in (0xffdf8a, 0xffa22c, 0xff5a10, 0xc82a08)])
        i = t.astype(int)
        return c[i] + (c[np.minimum(i + 1, 3)] - c[i]) * (t - i)[:, None]
    from .props import FLAME
    made.clay(clay, {0: FLAME}, shade=shade)
    made.parts['glow'] = [q * .5 for q in made.parts['glow']]
    return made


PARTS = dict(tree=tree, ground=ground, winch=winch, hearth=hearth, booth=booth, far=far)
# The same lights as in Descent.cpp, for a look at the camp in Blender.
LAMPS = (Lamp((-190, -372, 70), 0xff9a4a, 25 * BALL, 25), Lamp((120, 252, 150), 0xffb866, 8 * BALL, 14), Lamp((190, 470, 210), 0xffc06a, 7 * BALL, 14),
         Lamp((226, -650, 130), 0xffc06a, 4 * BALL, 12), Lamp((-60, 112, 300), 0xffc06a, 5 * BALL, 12))


def piece(name, part):
    made = PARTS[part](name)
    made.name = name
    return made

"""What every hall of the Deep is built around: a floor with the shaft and the
crevasse in it, a back wall with openings, and the overhang in front.

Each function takes the region's own matter. The defaults are the Shallows.
"""
import numpy as np

from fabrics import Finish

from . import mason, root
from .kit import Clay, Model, linear
from .mason import Stuff

LIME = Stuff(0x77716c, 0x66717f, finish=Finish('Stone'))
SLAB = Stuff(0x575256, 0x4c5662, top=.20, finish=Finish('Stone'))
TRIM = Stuff(0x8d7f6c, 0x7b7b80, line=.30, finish=Finish('Stone'))
ROCK = Stuff(0x4a4752, 0x585058, vary=(6, .03, .05), finish=Finish('Rock'))
BRASS = Stuff(0xa9773a, vary=(2, .02, .03), line=.5, mottle=.03, finish=Finish('Bronze'))
IRON = Stuff(0x3c3f4b, line=.6, vary=(4, .02, .03), finish=Finish('Iron'))
OAK = Stuff(0x6d4a36, 0x59423a, vary=(5, .05, .07), line=.3, finish=Finish('Wood'))
SOIL = Stuff(0x2a2734, vary=(2, .01, .01), finish=Finish('Soil'))

HALF, SPRING, RISE = 148., 236., 1.12
BAYS = (-1059., -336., 387., 1110.)
PIERS = (-874., -551., -121., 172., 602., 925.)
TOP = SPRING + mason.crown(HALF, RISE)
CLEFT = (358., 474.)  # The crevasse that a bridge crosses. It ends at X 420.


def well(model, rng, rim=TRIM, wall=LIME):
    """The rim of the shaft and the stones that line it."""
    for ring, (r, z, h, deep, stuff, n) in enumerate(((151, 2, 10, 20, rim, 13), (146, -37, 27, 15, wall, 9), (148, -92, 26, 16, wall, 10), (146, -142, 23, 15, wall, 9))):
        for i in range(n):
            a0, a1 = [np.pi * (k / n - .5) for k in (i, i + 1)]
            a0, a1 = a0 + .012, a1 - .012
            corners = [(30 + np.cos(a) * q, np.sin(a) * q, z + s * h) for q in (r - deep, r + deep) for a in (a0, a1) for s in (-1, 1)]
            mason.hew(model, corners, stuff, rng, hide=((0, 0, -1),), chips=int(rng.random() < .3), wonky=(.01, .01, .04), low=z - h * 1.6, high=z + h, grain=22, light=1. if ring == 0 else .92 - .16 * ring)
        for side in (-1, 1):
            x = 27.
            while x > -266:
                w = min(rng.uniform(52, 84), x + 268)
                if x - w < -240:
                    w = x + 268
                mason.block(model, (x - w / 2, side * r, z), (w / 2 - 1.8, deep, h), stuff, rng, hide=((0, 0, -1),), chips=int(rng.random() < .4), wonky=(.02, .02, .04), low=z - h * 1.6, high=z + h,
                            grain=22, light=1. if ring == 0 else .92 - .16 * ring)
                x -= w


def crevasse(model, rng, slab=SLAB, rock=ROCK):
    """The floor has broken open from the cut to the middle of the hall."""
    # What is left of the paving hangs over its edge.
    for side, edge in ((-1, CLEFT[0]), (1, CLEFT[1])):
        x = -266.
        while x < 418:
            d = min(rng.uniform(58, 104), 424 - x)
            w = rng.uniform(26, 44)
            mason.block(model, (x + d / 2, edge + side * (w - rng.uniform(0, 15)), -15 - rng.uniform(0, 4)), (d / 2 - 2, w, 14), slab, rng, spin=(rng.uniform(-6, 6), rng.uniform(-1, 1), side * rng.uniform(0, 3.5)),
                        hide=((0, 0, -1),), chips=1 + int(rng.random() < .5), low=-40, high=6)
            x += d
        for z, deep in ((-52, 4), (-88, 18)):
            x = -262.
            while x < 420:
                d = rng.uniform(70, 130)
                mason.rock(model, (x + d / 2, edge + side * (26 - deep + rng.uniform(-5, 7)), z), (d * .6, 34, 27), rock, rng, cuts=8, lean=(-.1, -side * .6, .25), spin=rng.uniform(-6, 6), hide=((0, side, 0),),
                           light=.92 + z * .003)
                x += d
    for y in (372, 420, 462):
        mason.rock(model, (438 + rng.uniform(-6, 10), y, -44), (34, 34, 44), rock, rng, cuts=9, lean=(-.7, 0, .2), hide=((1, 0, 0),), light=.8)
    # Dark at the bottom, with a few blocks that did not get further.
    mason.block(model, (80, 416, -114), (350, 74, 6), Stuff(0x15131c, vary=(1, .01, .01), line=0, finish=Finish('Soil')), rng, chips=0, bevel=0, inset=0, grain=60)
    for _ in range(9):
        mason.rock(model, (rng.uniform(-220, 390), rng.uniform(384, 450), -102), rng.uniform(16, 32), rock, rng, light=.6)


def floor(model, rng, slab=SLAB, rock=ROCK, face=True, x1=560., *, soil=SOIL, cleft=True, roots=True, **how):
    """Flagstones, the shaft, the crevasse, and the cut through the ground below them."""
    cx, cy = root.path(0)

    def skip(x, y, d, w):
        # A stone may touch the rim but never cover the shaft.
        if cleft and x - d < 424 and abs(y - 416) < 62 + w:
            return True
        dx, dy = max(abs(x - 30) - d * .72, 0), max(abs(y) - w * .72, 0)
        return np.hypot(dx, dy) < 166 or (x - d * .6 < 30 and abs(y) - w * .72 < 164) or np.hypot(x - cx, y - cy) < 128
    mason.paving(model, rng, slab, -268, x1 + 60, -1180, 1180, skip=skip, **how)
    # A curb covers the cut edges of the paving around the rim.
    n = 11
    for i in range(n):
        a0, a1 = [np.pi * (k / n - .5) for k in (i, i + 1)]
        q0, q1 = 175, rng.uniform(204, 222)
        corners = [(30 + np.cos(a) * q, np.sin(a) * q, z) for q in (q0, q1) for a in (a0 + .011, a1 - .011) for z in (-20, rng.uniform(1.5, 5))]
        mason.hew(model, corners, slab, rng, hide=((0, 0, -1),), chips=int(rng.random() < .3), wonky=(.01, .01, .03), low=-34, high=6, grain=22)
    for side in (-1, 1):
        x = 27.
        while x > -264:
            w = min(rng.uniform(56, 96), x + 266)
            if x - w < -236:
                w = x + 266
            wide = rng.uniform(15, 21)
            mason.block(model, (x - w / 2, side * (175 + wide), -8), (w / 2 - 1.8, wide, rng.uniform(10, 13)), slab, rng, hide=((0, 0, -1),), chips=int(rng.random() < .3), wonky=(.02, .02, .04), low=-34, high=6, grain=22)
            x -= w
    # The root has lifted what lay around it.
    for i in range(30):
        a, q = rng.uniform(0, 2 * np.pi), rng.uniform(112, 188)
        x, y = cx + np.cos(a) * q, cy + np.sin(a) * q
        if np.hypot(x - 30, y) > 196:
            mason.block(model, (x, y, rng.uniform(-9, 4)), (rng.uniform(18, 36), rng.uniform(18, 38), 10), slab, rng, spin=(rng.uniform(0, 90), rng.uniform(-14, 14), rng.uniform(-14, 14)), hide=((0, 0, -1),))
    # Soil under everything.
    beds = [(180, -665, 430, 515), (420, 0, 200, 160)] + ([(180, 251, 430, 101), (525, 416, 85, 70), (180, 833, 430, 348)] if cleft else [(180, 665, 430, 515)])
    for x, y, d, w in beds:
        mason.block(model, (x, y, -40), (d, w, 14), soil, rng, chips=0, bevel=0, inset=0, grain=70)
    # Behind the cut it is dark. Nobody sees through the storey into the light beyond.
    backs = [(-660, 505, -98, 62), (0, 160, -156, 6)] + ([(254, 104, -98, 62), (827, 353, -98, 62), (416, 62, -140, 20)] if cleft else [(660, 505, -98, 62)])
    for y, w, z, h in backs:
        # Nothing hangs across the shaft, where people ride down. The dice fall as if it did,
        # so that every other stone stays where people have learned to walk around it.
        mason.block(model if y else Model("nowhere"), (-196, y, z), (8, w, h), soil, rng, chips=0, bevel=0, inset=0, grain=80, wonky=(0, 0, 0))
    if cleft:
        crevasse(model, rng, slab, rock)
    if not face:
        return
    # The cut: big stones on top of each other, with roots between them.
    for side in (-1, 1):
        y = side * 160.
        while abs(y) < 1180:
            w = rng.uniform(64, 150)
            for z, h in ((-52, 27), (-98, 24), (-132, 18)):
                if cleft and z > -120 and CLEFT[0] - w * .4 < y + side * w / 2 < CLEFT[1] + w * .4:
                    continue
                if rng.random() < .88:
                    mason.rock(model, (-246 + rng.uniform(-6, 12), y + side * (w / 2 + rng.uniform(-14, 14)), z), (34, w * .62, h * 1.25), rock, rng, cuts=8, lean=(-.5, .25, .2), spin=rng.uniform(-9, 9),
                               hide=((1, 0, 0),), light=1.05 + z * .0035)
            y += side * w
    if not roots:
        return
    c = Clay((-300, -1160, -160), (-200, 1160, 0), 4.)
    # Thin roots come out of one joint and find the next.
    for i in range(11):
        y = rng.choice([-1, 1]) * rng.uniform(200, 1080)
        drift = rng.choice([-1, 1]) * rng.uniform(20, 70)
        points = [(-236, y - drift * .4, -14), (-279, y, -30), (-283, y + drift * .5, -62), (-280, y + drift * .8, -98), (-262, y + drift * 1.5, -140)]
        root.limb(c, rng, [np.array(q) + rng.uniform(-5, 5, 3) * (0, 1, 1) for q in points], rng.uniform(3.6, 7), 2., 1000 * root.BARK, 6, 2)
    model.clay(c, root.BARK_PAINTS)


def wall(model, rng, bays=BAYS, stone=LIME, trim=TRIM, *, gap=None, mortar=0x26242f, beam=OAK, sign=None, x=540., rise=RISE):
    """Courses of stone with arches, a frieze, and teeth that carry the ceiling. `gap` gives the way from the
    edge of an opening of your own to a point (y, z) in centimeters, negative inside of it."""
    sign = medal if sign is None else sign

    def hole(y, z, w, h):
        return (gap is not None and gap(y, z) < w * .55) or any(mason.in_arch(max(abs(y - b) - w * .62, 0), max(z - h * .62, 0), HALF, SPRING, rise, 34) for b in bays)
    mason.courses(model, rng, stone, x + 8, -1180, 1180, 0, 476, hole=hole, tall=(50, 80))
    # The mortar behind them.
    y = np.linspace(-1180, 1180, 180)
    z = np.linspace(-6, 640, 60)
    yy, zz = np.meshgrid(y, z)
    keep = np.ones_like(yy, bool)
    for b in bays:
        keep &= ~np.vectorize(lambda a, c, b=b: mason.in_arch(a - b, c, HALF, SPRING, rise, 22))(yy, zz)
    if gap is not None:
        keep &= gap(yy, zz) > 0
    at = np.stack([np.full_like(yy, x + 34), yy, zz], -1).reshape(-1, 3)
    i = np.arange(len(at)).reshape(yy.shape)
    ok = keep[:-1, :-1] & keep[1:, :-1] & keep[:-1, 1:] & keep[1:, 1:]
    quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1)[ok]
    model.join(np.zeros((0, 3), int), quads, point=at, normal=(-1, 0, 0), dye=np.tile(linear(mortar), (len(at), 1)), wear=1., finish=Finish('Stone'), polished=.95)
    for b in bays:
        mason.arch(model, rng, trim, x, b, SPRING, HALF, rise=rise, band=44, count=8, keystuff=trim)
        sign(model, rng, (x - 32, b, SPRING + mason.crown(HALF, rise) + 26), 25)
    # Frieze, teeth and cornice. The ceiling's beams rest on them.
    for z, front, h, deep in ((498, x - 10, 21, 46), (588, x - 32, 17, 70)):
        y = -1180.
        while y < 1180:
            w = rng.uniform(110, 190)
            mason.block(model, (front + deep / 2, y + w / 2, z), (deep / 2, w / 2 - 2, h), trim, rng, spin=(0, rng.normal(0, .5), rng.normal(0, .3)), wonky=(0, .01, .05))
            y += w
    for i in range(-15, 16):
        y = i * 74 + rng.uniform(-3, 3)
        mason.block(model, (x + 6, y, 545), (30, 19, 27), stone if i % 2 else trim, rng, wonky=(0, .06, .04), bevel=5)
        if i % 3 == 0:
            for k in range(4):
                mason.block(model, (x - 10 - k * 120, y, 622 + rng.uniform(-2, 2)), (62, 17, 17), beam, rng, spin=(rng.normal(0, .8), rng.normal(0, .8), 0), wonky=(0, .06, .06), hide=((0, 0, 1),), light=.85 - .08 * k)


def medal(model, rng, at, size):
    """The bronze lozenge that marks the company's halls."""
    x, y, z = at
    for r, d, stuff in ((1., 0, BRASS), (.62, -5, IRON), (.34, -9, BRASS)):
        s = size * r
        corners = np.array([(x + d + k * 9, y + a, z + b) for k in (0, 1) for a, b in ((0, -s * 1.25), (-s, 0), (s, 0), (0, s * 1.25))], np.float64)
        mason.hew(model, corners, stuff, rng, wonky=(0, 0, 0), chips=0, bevel=3.2 * r + .6, inset=0, grain=0)


def door(model, rng, y, *, planks=7, missing=(), x=596., bars=True, oak=OAK, iron=IRON, brass=BRASS):
    """An oak door in one of the arches, with iron bands."""
    w = 2 * HALF / planks
    for i in range(planks):
        if i in missing:
            continue
        a = -HALF + w * (i + .5)
        inner = min(abs(a) + w * .4, HALF)
        r = HALF * RISE
        high = SPRING + np.sqrt(max(r * r - (inner + r - HALF) ** 2, 0)) + 14
        mason.block(model, (x + rng.uniform(-2, 2), y + a, high / 2), (8, w / 2 - 1.4, high / 2 - 2), oak, rng, spin=(0, 0, rng.normal(0, .5)), wonky=(0, .03, .0), bevel=4, inset=4, low=-60, high=high)
    if bars:
        for z in (76, 226, 330):
            half = HALF - 6 if z < SPRING else HALF * .72
            mason.block(model, (x - 11, y, z), (4.5, half, 11), iron, rng, spin=(0, 0, rng.normal(0, .6)), wonky=(0, .01, .08), bevel=2.6, inset=0)
            for k in np.arange(-half + 20, half, 44):
                mason.rock(model, (x - 17, y + k, z), (5.5, 6.5, 6.5), brass, rng, cuts=4, bevel=1.4, hide=((1, 0, 0),), spin=0)


def portcullis(model, rng, y, *, x=590., low=0., bar=8., gap=42., top=None):
    top = TOP + 10 if top is None else top
    for i in range(int(2 * HALF / gap) + 1):
        a = -HALF + 8 + i * (2 * HALF - 16) / int(2 * HALF / gap)
        mason.block(model, (x, y + a, (low + top) / 2), (bar / 2, bar / 2 + .6, (top - low) / 2), IRON, rng, bevel=2, inset=0, wonky=(0, .1, 0), chips=0)
    for z in np.arange(low + 46, top - 20, 74):
        mason.block(model, (x - 4, y, z), (bar / 2, HALF, bar / 2 + 1.5), IRON, rng, bevel=2, inset=0, wonky=(0, 0, .1), chips=0, spin=(0, 0, rng.normal(0, .3)))


def fringe(model, rng, rock=ROCK, roots=True):
    """What hangs into the picture from the cut above it: dark, near and quiet."""
    c = Clay((-330, -1100, 470), (-215, 1100, 660), 5.)
    for y in (-905, -780, -640, -474, -420, 508, 560, 690, 850, 1010) if roots else ():
        y = y + rng.uniform(-14, 14)
        long = rng.uniform(50, 150)
        root.limb(c, rng, [(-262, y, 660), (-268 + rng.uniform(-10, 10), y + rng.uniform(-16, 16), 648 - long * .4), (-272 + rng.uniform(-14, 14), y + rng.uniform(-30, 30), 640 - long * .8), (-270, y + rng.uniform(-40, 40), 636 - long)],
                  rng.uniform(4.5, 10), 1.8, 1000 * root.BARK, 6, 2)
    if roots:
        model.clay(c, root.BARK_PAINTS, shade=lambda p, n, dye, *_: dye * .38)
    for y in (-1000, -700, -540, 620, 760, 930):
        mason.rock(model, (-246, y + rng.uniform(-20, 20), 648), (30, rng.uniform(34, 74), rng.uniform(20, 44)), rock, rng, cuts=9, hide=((1, 0, 0), (0, 0, 1)), light=.55)


def creepers(model, rng):
    """The great root's children have found the mortar."""
    c = Clay((440, -760, -10), (560, 760, 660), 4.4)
    for points, r in (([(505, -60, 650), (492, -150, 560), (500, -300, 528), (492, -440, 556), (498, -560, 486), (500, -640, 330)], 15),
                      ([(500, -300, 528), (498, -330, 470), (504, -500, 392), (500, -524, 250), (492, -512, 90), (470, -500, -8)], 9),
                      ([(505, 170, 650), (492, 232, 545), (498, 380, 520), (494, 540, 556), (500, 640, 470), (498, 700, 300)], 14),
                      ([(498, 380, 520), (504, 560, 430), (500, 578, 260), (490, 566, 80), (460, 580, -8)], 8)):
        root.limb(c, rng, points, r, 3.2, 1000 * root.BARK, 6, 3)
    model.clay(c, root.BARK_PAINTS)

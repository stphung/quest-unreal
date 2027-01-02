"""Layers 1 to 3. Old limestone halls where the cold air still finds its way down."""
import numpy as np

from fabrics import Finish

from . import mason, props, rig, shell
from .kit import Clay, Lamp, Model, capsule, linear, mix, noise
from .mason import Stuff
from .shell import BAYS, BRASS, HALF, IRON, LIME, OAK, PIERS, ROCK, TRIM

# The Red Fault from floor to ceiling: where its middle runs, and how wide it gapes.
FAULT = ((-14, 0), (18, 88), (-22, 170), (26, 262), (-6, 352), (22, 452), (4, 640))
GAPE = (112, 84, 104, 70, 78, 46, 30)


def gap(y, z, at):
    """Centimeters from the edge of the fault. Inside it is negative."""
    heights = [q[1] for q in FAULT]
    return np.abs(y - at - np.interp(z, heights, [q[0] for q in FAULT])) - np.interp(z, heights, GAPE)


def padlock(model, rng, at, size, open_):
    """Taller than a person. Its shackle is the size of a doorway."""
    x, y, z = at
    s = size
    outline = [(-.62, 0), (.62, 0), (.74, .30), (.70, .98), (.46, 1.20), (-.46, 1.20), (-.70, .98), (-.74, .30)]
    import bmesh
    bm = bmesh.new()
    rings = [[bm.verts.new((x + d, y + a * s * k, z + b * s * k + (1 - k) * s * .55)) for a, b in outline] for d, k in ((-.24 * s, .88), (-.15 * s, 1.), (.15 * s, 1.))]
    for a, b in zip(rings, rings[1:]):
        for i in range(len(outline)):
            j = (i + 1) % len(outline)
            bm.faces.new((a[i], a[j], b[j], b[i]))
    bm.faces.new(rings[0])
    bm.faces.new(rings[-1][::-1])
    mason._finish(bm, model, IRON, rng, bevel=4., inset=6, grain=26, hide=((1, 0, 0),), order=0., low=z, high=z + s * 1.2)
    # A face plate, and a keyhole that somebody could climb through.
    for r, d, stuff in ((.40, -.25, BRASS), (.27, -.29, IRON)):
        corners = np.array([(x + d * s + k * 7, y + a * s, z + s * .56 + b * s) for k in (0, 1) for a, b in ((0, -r * 1.12), (-r, 0), (r, 0), (0, r * 1.12))], np.float64)
        mason.hew(model, corners, stuff, rng, wonky=(0, 0, 0), chips=0, bevel=3, inset=0, grain=0)
    # The black keyhole is a silhouette over the metal plate.
    hole = Stuff(0x120c10, rough=1., vary=(0, 0, 0), line=0, top=0, mottle=0, warm=0)
    for a, b, w, h in ((0, .62, .085, .085), (0, .46, .045, .15)):
        mason.block(model, (x - .315 * s, y + a * s, z + b * s), (3, w * s, h * s), hole, rng, chips=0, bevel=4 if w > .06 else 2, inset=0, grain=0, wonky=(0, 0, 0))
    c = Clay((x - .3 * s, y - 1.2 * s, z + s * .8), (x + .3 * s, y + 1.2 * s, z + s * 2.5), 3.)
    arc = [(np.cos(t), np.sin(t)) for t in np.linspace(np.pi, 0, 13)]
    line = [(-1, -.5)] + arc + ([(1, -.5)] if not open_ else [(1, -.08)])
    lift = .26 * s if open_ else 0
    points = [np.array([x, y + a * .42 * s + (.03 * s if open_ else 0), z + s * 1.42 + lift + b * .50 * s]) for a, b in line]
    for a, b in zip(points, points[1:]):
        c.add(lambda p, a=a, b=b: capsule(p, a, b, .105 * s), np.minimum(a, b) - .12 * s, np.maximum(a, b) + .12 * s, 0, 2)
    model.clay(c, {0: props.IRON})


def tablet(model, rng, y):
    """The patrol's own map, cut into one great slab. Only the last way still glows."""
    x = 520.
    mason.block(model, (x, y, 214), (17, 132, 206), Stuff(0x8a857c, line=.34, vary=(2, .01, .02), mottle=.08, finish=Finish('Stone')), rng, spin=(0, 2.5, -1.6), wonky=(0, .03, .03), chips=3, bite=(.04, .10), bevel=8, inset=9, grain=16)
    # Carved grooves are dark strokes with a light lower lip.
    def groove(points, hot):
        for (a, b), (c, d) in zip(points, points[1:]):
            mid, half = ((a + c) / 2, (b + d) / 2), (abs(c - a) / 2 + 4.2, abs(d - b) / 2 + 4.2)
            deep = Stuff(0xffa23c, glow=1.3, rough=1, line=.0, top=0, mottle=0, vary=(0, 0, 0), wear=0) if hot else Stuff(0x2c2a36, line=.0, top=0, vary=(0, 0, 0), mottle=0, finish=Finish('Stone'))
            mason.block(model, (x - 18.5 - mid[1] * .044, y + mid[0], mid[1]), (1.6, *half), deep, rng, chips=0, bevel=0, inset=0, grain=0, wonky=(0, 0, 0), hide=((1, 0, 0),))
    groove([(-96, 60), (-96, 128), (-52, 128), (-52, 96), (-14, 96)], False)
    groove([(-96, 350), (-96, 300), (-30, 300), (-30, 246), (-70, 246), (-70, 196)], False)
    groove([(92, 70), (92, 150), (44, 150), (44, 214), (96, 214), (96, 262)], False)
    groove([(-14, 96), (-14, 172), (18, 172), (18, 286), (62, 286), (62, 344)], True)
    for a, b in ((-14, 96), (62, 344), (-70, 196), (96, 262), (-96, 60)):
        mason.rock(model, (x - 21 - b * .044, y + a, b), (4, 9, 9), Stuff(0xffc05c, glow=1.6, wear=0, line=0, top=0) if (a, b) in ((-14, 96), (62, 344)) else BRASS, rng, cuts=5, bevel=1.5, spin=0, hide=((1, 0, 0),))
    for s in (-1, 1):
        mason.block(model, (x + 4, y + s * 118, 18), (30, 26, 18), TRIM, rng)


def pikes(model, rng, y):
    x = 500.
    for z in (64, 196):
        mason.block(model, (x, y, z), (6, 96, 6), OAK, rng, bevel=2.5, inset=0)
    for s in (-1, 1):
        mason.block(model, (x + 6, y + s * 92, 108), (7, 7, 108), OAK, rng, bevel=2.5, inset=0)
    for k in range(5):
        a = y - 68 + k * 33 + rng.uniform(-3, 3)
        if k == 3:
            continue
        tilt = rng.normal(0, 1.6)
        mason.block(model, (x - 9, a, 158), (2.6, 2.8, 158), OAK, rng, spin=(0, -3, tilt), bevel=1, inset=0, chips=0)
        corners = [(x - 9 + 14 + d * 2.4, a + np.radians(tilt) * -158 * -1 + b * w, zz) for d in (-1, 1) for b in (-1, 1) for zz, w in ((306, 10), (356, .8))]
        mason.hew(model, corners, IRON, rng, wonky=(0, 0, 0), chips=0, bevel=1, inset=0, grain=0)


def rift(model, rng, y, color=0xff4326):
    """The Red Fault: the whole wall has split, and something burns behind it."""
    dark = Stuff(0x3a2a30, 0x4a2c2c, vary=(4, .03, .05), finish=Finish('Rock'))
    for side in (-1, 1):
        for k in range(22):
            z = k / 21 * 600
            a = np.interp(z, [q[1] for q in FAULT], [q[0] for q in FAULT])
            w = np.interp(z, [q[1] for q in FAULT], GAPE) * rng.uniform(.9, 1.15)
            s = rng.uniform(24, 46)
            mason.rock(model, (540 + rng.uniform(-10, 30), y + a + side * (w + s * .7), z + s * .3), (s * .9, s, s * .95), dark if rng.random() < .6 else ROCK, rng, cuts=9, lean=(-.4, -side * .7, .1), hide=((1, 0, 0),))
    # Broken stairs of rock on both sides lead the eye to the fire.
    for x, reach in ((660, 96), (780, 78)):
        for k in range(14):
            z = k * 44
            for side in (-1, 1):
                mason.rock(model, (x + rng.uniform(-20, 40), y + side * (reach + rng.uniform(0, 40)), z), rng.uniform(34, 58), dark, rng, cuts=8, hide=((1, 0, 0),))
    # Deep inside it glows like a wall of embers: cooled plates, and fire between them.
    grid_y, grid_z = np.meshgrid(np.linspace(-190, 190, 90), np.linspace(-90, 660, 170))
    flat = np.stack([grid_y, grid_z], -1).reshape(-1, 2)
    a, b, _ = noise.cells(np.column_stack([flat[:, 0] * .021, flat[:, 1] * .015, np.zeros(len(flat))]) + .22 * noise.fbm(np.column_stack([flat * .02, np.zeros(len(flat))]), 2, 3)[:, None], 12)
    seam = np.clip(1 - (b - a) / .30, 0, 1).reshape(grid_y.shape)
    low = np.clip(1 - (grid_z + 60) / 700, .15, 1)
    heat = np.clip(seam ** 1.5 * (.5 + .9 * low) + .22 * low, 0, 1.2)
    at = np.stack([900 + 26 * seam, y + grid_y, grid_z], -1)
    dye = mix(np.broadcast_to(linear(0x3a0a0c), at.shape), np.broadcast_to(linear(color), at.shape), np.clip(heat * 1.7, 0, 1))
    dye = mix(dye, np.broadcast_to(linear(0xffb24a), at.shape), np.clip(heat * 1.8 - .95, 0, 1))
    props.sheet(model, at, dye=dye, glow=.5 + 1.1 * np.clip(heat, 0, 1).reshape(-1), wear=0, rough=1)
    for k in range(5):
        if k in (0, 1, 3):
            mason.rock(model, (820, y + rng.uniform(-60, 60), 40 + 130 * k), (30, rng.uniform(24, 46), rng.uniform(20, 40)), dark, rng, cuts=8, hide=((1, 0, 0),), light=.5)


def far(rng, layer):
    """Three rows of barrack vaults, and a stair to one slit of daylight."""
    made = Model(f'DeepFar{layer:02d}')
    grey = Stuff(0x6d6a70, 0x646e7c, finish=Finish('Stone'))
    mason.paving(made, rng, Stuff(0x5c5a62, finish=Finish('Stone')), 640, 2300, -1700, 1700, row=(150, 220), grain=0, inset=8)
    for k, (x, half, spring, step_) in enumerate(((1010, 118, 214, 330), (1560, 112, 208, 318), (2250, 118, 214, 340))):
        shift = (25, 190, 60)[k]
        bays = [shift + step_ * i for i in range(-6, 7)]
        for b in bays:
            mason.arch(made, rng, grey, x, b, spring, half, rise=1.1, band=40, count=6, deep=40, grain=0, key=k == 0, jamb=True)
        mason.courses(made, rng, grey, x + 6, -1900, 1900, 0, 640, tall=(80, 120), grain=0,
                      hole=lambda y, z, w, h, bays=bays, half=half, spring=spring: any(mason.in_arch(max(abs(y - b) - w * .6, 0), max(z - h * .6, 0), half, spring, 1.1, 26) for b in bays))
    # The stair climbs behind the right hand vaults.
    for i in range(15):
        mason.block(made, (1180 + i * 22, 470 + i * 4, i * 19 + 8), (60, 96, 11), grey, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)))
    y, z = np.meshgrid(np.linspace(-2300, 2300, 60), np.linspace(-30, 900, 30))
    t = np.clip((z + 30) / 930, 0, 1)
    slit = np.exp(-((y - 560) / 150) ** 2)
    dye = mix(np.broadcast_to(linear(0x232c4a), (*y.shape, 3)), np.broadcast_to(linear(0xb9cdf2), (*y.shape, 3)), np.clip(.16 + .55 * t ** 1.4 + .75 * slit, 0, 1))
    props.sheet(made, np.stack([np.full_like(y, 2700.), y, z], -1), dye=dye, glow=.40, wear=0, rough=1)
    return made


def build(layer):
    rng = np.random.default_rng(100 + layer)
    hall = Model(f'DeepHall{layer:02d}')
    bays = tuple(b for b in BAYS if not (layer == 3 and b == 387.))
    shell.wall(hall, rng, bays, gap=(lambda y, z: gap(y, z, 392)) if layer == 3 else None)
    shell.floor(hall, rng)
    shell.well(hall, rng)
    for y in PIERS:
        mason.column(hall, rng, (486, y, 0), 478, 42, stuff=LIME, trim=TRIM, band=BRASS)
    shell.creepers(hall, rng)
    shell.fringe(hall, rng)
    for y in (-700, 730, 1030, -230, 285):
        mason.rubble(hall, rng, ROCK, (rng.uniform(420, 486), y, 0), 52, 7, size=(8, 30))
    lamps = [rig.key('shallows'), rig.card('shallows')] + [rig.lantern('shallows', (66, y, 205)) for y in (-172, 172)]
    lamps += [rig.torch('shallows', (396, y, 352)) for y in PIERS[2:4] if layer < 3 or y < 0]
    lamps += [rig.window('shallows', y, 180, 2 * HALF, 340, shadow=y == 387.) for y in bays if (layer, y) != (2, -336.)]
    if layer == 1:
        shell.door(hall, rng, -336, missing=(4,))
        padlock(hall, rng, (430, 372, 6), 118, False)
        lamps.append(rig.star('shallows', (300, 180, 420), (420, 372, 80), 16))
    elif layer == 2:
        tablet(hall, rng, -336)
        shell.portcullis(hall, rng, 387, low=210)
        pikes(hall, rng, 330)
        lamps.append(rig.star('shallows', (430, -190, 430), (500, -350, 200), 9, 0xffa24a, 30))
    else:
        shell.door(hall, rng, -336)
        rift(hall, rng, 392)
        lamps += [Lamp((700, 392, 220), 0xff4326, 150, 40, role='C'), Lamp((470, 392, 130), 0xff5a2c, 34, 30, role='C')]
    for y in PIERS:
        if y in (-121, 172) and not (layer == 3 and y == 172):
            props.torch(hall, (404, y, 332), size=1.2, wall=38)
        else:
            props.banner(hall, (426, y, 446), 68, 214, seed=int(abs(y)), cloth=(0x341318, 0x7c2b28, 0xb8503e) if layer < 3 else (0x14162e, 0x2c3563, 0x5b6ba0))
    return dict(hall=hall, far=far(rng, layer), lamps=lamps)

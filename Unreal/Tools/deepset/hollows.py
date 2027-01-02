"""Layers 8 to 12, the Hollows: columns of black basalt, ribs of a stone animal, and crystals with a light inside."""
import numpy as np

from fabrics import Fabric, Finish

from . import mason, props, rig, root, shell
from .kit import Clay, Lamp, Model, Paint, linear, mix, noise, step
from .mason import Stuff
from .sdf import capsule
from .warrens import around, bend, beside, beyond, bundle, crate, lantern, mosaic, plate, pose, ring, settle, shard, traveller, tube

# The stone is nearly grey. The violet comes from the light.
BASALT = Stuff(0x45465e, 0x504b66, vary=(7, .03, .05), line=.32, top=.30, finish=Finish('Rock'), polished=.55)
SLAB = Stuff(0x2f3046, 0x3a364f, vary=(7, .03, .04), line=.26, top=.14, finish=Finish('Stone'), polished=.20)
RIM = Stuff(0x77759a, 0x696c8c, vary=(5, .03, .04), line=.30, finish=Finish('Stone'))
RIBS = Stuff(0x3a3850, 0x44405a, vary=(4, .03, .04), line=.34, top=.34, finish=Finish('Stone'), polished=.6)
BONE = Stuff(0x8d86a0, 0x7b7894, vary=(4, .03, .04), line=.26, top=.2, finish=Finish('Bone'))
NIGHT = Stuff(0x15162a, vary=(2, .01, .01), line=0, top=0)  # Tunnel blackout.
SOIL = Stuff(0x1b1b2c, vary=(2, .01, .01), finish=Finish('Soil'))
CRYSTAL = Stuff(0x2c5f8a, 0x4a56a0, vary=(6, .05, .06), line=.5, top=.3, warm=0, finish=Finish('Crystal'))
WOOD = Stuff(0x54434a, 0x4a3f50, vary=(5, .04, .05), line=.3, finish=Finish('Wood'))
IRON = Stuff(0x34343f, line=.6, vary=(4, .02, .03), finish=Finish('Iron'))
CLOTH = Stuff(0x8c86a0, 0x7f7b98, vary=(3, .02, .03), line=.18, finish=Fabric('Canvas'))

CYAN = ((0, 0x0c1a30), (.20, 0x1a4e80), (.46, 0x35c8f0), (.72, 0x9ce9fb), (1, 0xeafcff))
VIOLET = ((0, 0x140f2c), (.22, 0x3a2f86), (.52, 0x7f6be0), (.80, 0xbdb0ff), (1, 0xf0ebff))
DEEP = ((0, 0x10122a), (.4, 0x232a58), (.8, 0x3d4a92), (1, 0x7f8fe0))


# ── The kit of this region ─────────────────────────────────────────────────

def ground(model, rng, *, slab=SLAB, rock=BASALT):
    """A causeway: the heads of a thousand columns, worn flat and wet. The cut shows how far down they go."""
    shell.floor(model, rng, slab, rock, x1=-400, soil=SOIL, face=False)
    foot = np.array(root.path(0))

    def avoid(shape):
        shape = around(shape)
        return shape if shape is None else beside(shape, foot, 128)
    for shape in mosaic(rng, (-268, -1180), (640, 1180), (92, 106), gap=4.5, stray=.20, lost=0, avoid=avoid):
        plate(model, shape, slab, rng, front=-abs(rng.normal(0, 1.9)), deep=26, axis=2, tilt=rng.normal(0, .007, 2), chips=int(rng.random() < .22), bevel=5, inset=6, low=-44, high=4)
    y = -1175.
    while y < 1175:
        w = rng.uniform(36, 50)
        m = y + w
        y += 2 * w - 3
        if abs(m) < 168 + w or 358 - w * .5 < m < 474 + w * .5:
            continue
        a = np.radians(np.arange(0, 360, 60) + 30 + rng.uniform(-5, 5))
        six = np.column_stack([-232 + np.cos(a) * w * 1.1 + rng.uniform(-7, 7), m + np.sin(a) * w * 1.14])
        top = -28 - rng.uniform(0, 8)
        for deep in (rng.uniform(44, 74), 0):
            low = top - deep if deep else -172
            plate(model, six + rng.normal(0, 1.5, 2), rock, rng, front=top, deep=top - low - 2, axis=2, bevel=5, inset=0, grain=20, chips=int(rng.random() < .4), light=1 + top * .003)
            top = low


def fringe(model, rng, spots=(-960, -850, -700, -590, -470, 470, 560, 660, 800, 930, 1040)):
    """Broken columns hang from the cut above."""
    for y in spots:
        for k in range(int(rng.integers(1, 4))):
            r = rng.uniform(17, 32)
            a = np.radians(np.arange(0, 360, 60) + 30)
            six = np.column_stack([-246 + np.cos(a) * r, y + k * 44 + np.sin(a) * r * 1.1])
            low = 636 - rng.uniform(8, 88)
            plate(model, six, BASALT, rng, front=low + 90, deep=90, axis=2, bevel=4, inset=0, grain=0, light=.42, tilt=rng.normal(0, .1, 2))
            mason.hull(model, np.vstack([np.column_stack([six * .97 + six.mean(0) * .03, np.full(6, low + 3.)]), [[*six.mean(0), low - r * .4]]]), BASALT, rng, bevel=3, grain=0, inset=0, light=.42, hide=((0, 0, 1),))


def pipes(model, rng, y0, y1, x, height, *, rows=4, r=37., stuff=BASALT, light=1., wide=1.):
    """Columns like the pipes of an organ. `height(y, row)` says how high they stand. The first row stands in front."""
    for row in range(rows):
        y = y0 + (row % 2) * r * .9
        while y < y1:
            w = r * rng.uniform(.88, 1.12)
            a = np.radians(np.arange(0, 360, 60) + rng.uniform(-6, 6))
            six = np.column_stack([x + row * r * 1.52 + np.cos(a) * w * 1.12 + rng.uniform(-4, 4), y + np.sin(a) * w * 1.12])
            h = height(y, row)
            if h is not None and h > 4:
                h *= rng.uniform(.93, 1.06)
                plate(model, six, stuff, rng, front=h, deep=h + 12, axis=2, tilt=(rng.uniform(-.34, -.04), rng.normal(0, .12)), bevel=5, inset=5, grain=30, chips=int(rng.random() < .5), low=0, high=640, light=light * (1 - .05 * row) * rng.uniform(.94, 1.06))
            y += w * 1.96 * wide


def rib(model, rng, points, r, stuff=RIBS, *, count=9, flat=1.5, light=1., turn=0., glow=0., spur=.0):
    """One rib of the animal, in pieces, as if it had been carved from vertebrae. `r` runs from its foot to its tip."""
    line = bend(points, 12)
    far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    joints = np.linspace(0, far[-1], count + 1) + np.concatenate([[0], rng.normal(0, far[-1] / count * .09, count - 1), [0]])
    at = np.column_stack([np.interp(joints, far, line[:, k]) for k in range(3)])
    width = np.interp(joints / far[-1], np.linspace(0, 1, len(r)), r)
    for i in range(count):
        a, b = at[i], at[i + 1]
        way = (b - a) / np.linalg.norm(b - a)
        side = np.cross(way, (1, 0, 0))
        side /= max(np.linalg.norm(side), 1e-6)
        front = np.cross(side, way)
        front *= -np.sign(front[0]) or 1
        t = np.radians(np.array([0, 58, 122, 180, 238, 302]) + turn)
        ends = []
        for p, w in ((a, width[i] * 1.12), (a + (b - a) * .36, width[i] * .5 + width[i + 1] * .62), (b, width[i + 1] * .94)):
            ends.append(p + (front * np.cos(t)[:, None] * flat + side * np.sin(t)[:, None]) * w * rng.uniform(.95, 1.05, (6, 1)))
        points_ = np.vstack(ends)
        if spur and i % 2 == 1:
            points_ = np.vstack([points_, a + (b - a) * .3 + front * width[i] * (flat + spur)])
        mason.hull(model, points_, stuff, rng, bevel=min(6, width[i] * .16), inset=0, grain=24, chips=int(rng.random() < .3), hide=(), low=0, high=640, light=light * rng.uniform(.95, 1.05))
        if glow:
            model.parts['glow'][-1][:] = glow


def scale(stops, t):
    """Colors at places from 0 to 1, mixed as light."""
    at, colors = [s[0] for s in stops], np.array([linear(s[1]) for s in stops])
    return np.column_stack([np.interp(t, at, colors[:, k]) for k in range(3)])


def spire(model, rng, foot, way, r, long, *, colors=CYAN, glow=1., sides=6, heart=.50, dim=.04, belly=.26, stuff=CRYSTAL):
    """A crystal with big clean faces: a dark foot, a bright heart, and a pale tip."""
    foot, way = np.asarray(foot, np.float64), np.asarray(way, np.float64) / np.linalg.norm(way)
    shard(model, foot, way, r, long, stuff, rng, sides=sides, belly=belly)
    p, n, dye, shine = (model.parts[k][-1] for k in ('point', 'normal', 'dye', 'glow'))
    t = np.clip(((p - foot) @ way) / long, 0, 1)
    # Every face has its own light.
    face = .5 + .5 * np.sin(np.round(n, 1) @ np.array([5.1, 9.7, 3.3]) + foot[1] * .1)
    lum = np.clip(t * 1.06 + .24 * (face - .5), 0, 1)
    edge = np.clip(dye.max(-1) / max(float(np.percentile(dye.max(-1), 60)), 1e-4) - 1, 0, 1)
    dye[:] = scale(colors, lum) * (.55 + .75 * face + .4 * edge)[:, None]
    shine[:] = (glow * (dim + np.interp(t, [0, .12, heart, .8, 1], [0, .10, 1., .66, .55]) * (.34 + .66 * face))).reshape(shine.shape)


def cluster(model, rng, at, r, long, *, count=6, spread=.55, colors=CYAN, glow=.8, lean=(0, 0), around=1., stuff=CRYSTAL):
    """One big crystal and its children."""
    x, y, z = at
    spire(model, rng, (x, y, z - 8), (lean[0], lean[1], 1), r, long, colors=colors, glow=glow, stuff=stuff)
    for k in range(count):
        a = 2 * np.pi * (k + rng.uniform(-.3, .3)) / count
        q = rng.uniform(.34, .62)
        d = np.array([-abs(np.cos(a)) if k % 3 else np.cos(a), np.sin(a)]) * r * around * rng.uniform(1.1, 1.7)
        spire(model, rng, (x + d[0], y + d[1], z - 8), (lean[0] + d[0] / r * spread * .3, lean[1] + d[1] / r * spread * .42, 1), r * q, long * q * rng.uniform(.75, 1.1), colors=colors, glow=glow * rng.uniform(.5, .9), stuff=stuff)


def mouth(model, rng, y, z, r, x=470., *, high=1.12, count=9, band=34., long=420., stuff=BASALT, rim=.0, turn=0.):
    """A round way into the dark. Only its edge catches some light."""
    ring(model, rng, stuff, x, y, z, r, band, 74, count, high=high, span=(turn, turn + 360), swell=.34, chips=1, inset=4, bevel=7)
    for i in range(1, 5):
        ring(model, rng, stuff, x + i * 72, y + rng.uniform(-9, 9), z - i * 7, r * (1 - .035 * i), 30, 69, 8, high=high, span=(turn + i * 17, turn + 360 + i * 17), swell=.2, chips=0, inset=0, grain=0, light=.8 - .16 * i)
    mason.block(model, (x + 5 * 72, y, z - 30), (4, r * 1.4, r * 1.6), NIGHT, rng, chips=0, bevel=0, inset=0)


def lake(model, rng, x0, x1, y0, y1, z=-9., *, dye=0x0a0c1c, wave=2.2):
    """Black water. It keeps still, and shows whatever stands above it."""
    x, y = np.meshgrid(np.linspace(x0, x1, 40), np.linspace(y0, y1, 60), indexing='ij')
    p = np.stack([x, y], -1).reshape(-1, 2)
    lift = noise.fbm(np.column_stack([p * (.010, .0035), np.zeros(len(p))]), 2, 7).reshape(x.shape) * wave
    props.sheet(model, np.stack([x, y, z + lift], -1), dye=np.broadcast_to(linear(dye), (*x.shape, 3)), wear=0, glow=0, thick=1., finish=Finish('Water', wear=1.))


def heaven(model, at, colors, *, wide=700., tall=380., glow=1.2, x=2620., core=(.34, .40), streaks=0., seed=3, also=None):
    """The last thing that can be seen, brightest behind `at` on the back wall. Torn bands of mist may cross it."""
    y, z = np.meshgrid(np.linspace(-2500, 2500, 150), np.linspace(-160, 900, 70))
    y0, z0 = beyond(*at, x)
    outer = np.exp(-((y - y0) / wide) ** 2 - ((z - z0) / tall) ** 2)
    inner = np.exp(-(((y - y0) / (wide * core[0])) ** 2 + ((z - z0) / (tall * core[1])) ** 2))
    if also:
        (yb, zb), wb, tb = beyond(*also[0], x), *also[1:]
        outer = np.maximum(outer, .85 * np.exp(-((y - yb) / wb) ** 2 - ((z - zb) / tb) ** 2))
    if streaks:
        p = np.column_stack([y.ravel() * .0021 + z.ravel() * .0006, z.ravel() * .0105, np.zeros(y.size)])
        band = noise.fbm(p, 4, seed).reshape(y.shape)
        veil = step(-.02, .30, band) * streaks
        outer, inner = outer * (1 - .55 * veil), inner * (1 - veil)
    base = [np.broadcast_to(linear(c), (*y.shape, 3)) for c in colors]
    dye = mix(mix(base[0], base[1], np.clip(.05 + .9 * outer, 0, 1)), base[2], np.clip(inner, 0, 1))
    props.sheet(model, np.stack([np.full_like(y, x), y, z], -1), dye=dye, glow=glow, wear=0, rough=1)


def nave(made, rng, x, half, *, y=0., high=470., r=(46, 34, 20), pale=0., lean=60., light=1.):
    """Two far ribs that nearly meet, like the roof of a church."""
    tone = Stuff(RIBS.base, RIBS.odd, vary=(4, .03, .04), line=.3, top=.3, glow=pale, finish=Finish('Stone'))
    for s in (-1, 1):
        rib(made, rng, [(x, y + s * half, -20), (x - lean * .2, y + s * half * 1.10, high * .40), (x - lean * .6, y + s * half * .84, high * .80), (x - lean, y + s * half * .30, high * 1.12)], r, tone, count=8, light=light)


# ── What lies beyond ───────────────────────────────────────────────────────

def far_geode(rng, layer):
    """A geode as high as a cathedral, with a black lake in it."""
    made = Model(f'DeepFar{layer:02d}')
    lake(made, rng, 640, 2600, -2200, 2300)
    for shape in mosaic(rng, (600, -1300), (980, 1500), (120, 130), gap=6, stray=.25):
        if rng.random() < np.interp(shape[:, 0].mean(), [640, 980], [1., .25]):
            plate(made, shape, SLAB, rng, front=rng.uniform(-6, 10), deep=30, axis=2, bevel=6, inset=0, grain=0)
    for x, half, pale in ((1080, 640, .03), (1560, 760, .08), (2060, 880, .16)):
        nave(made, rng, x, half, y=150 * x / 1500, high=beyond(0, 560, x)[1] + 60, pale=pale, r=(58, 42, 22))
    # Crystals line the shore, and all of them point to the middle.
    for x, n, size, glow in ((1300, 11, 1., .16), (1820, 13, 1.25, .26), (2350, 17, 1.5, .40)):
        for y in np.linspace(-1300, 1700, n):
            y = y + rng.uniform(-60, 60)
            r = rng.uniform(26, 50) * size
            spire(made, rng, (x + rng.uniform(-70, 70), y, -16), (0, np.clip((260 - y) / 1500, -.5, .5) + rng.uniform(-.15, .15), 1), r, r * rng.uniform(3.6, 6.4), colors=(CYAN, VIOLET, VIOLET)[int(rng.integers(3))], glow=glow, dim=.05)
    shore(made, rng)
    heaven(made, (400, 400), (0x171a3c, 0x4a4fb0, 0xaeb4ff), wide=900, tall=460, glow=1.1)
    return made


# ── The five halls ─────────────────────────────────────────────────────────

def roof(model, rng, edge, *, x=560., y0=-1200., y1=1200., r=40., stuff=BASALT, top=700., rows=3):
    """The heads of columns that hang from the ceiling. `edge` gives their lower end for any y."""
    for row in range(rows):
        y = y0 + (row % 2) * r
        while y < y1:
            w = r * rng.uniform(.85, 1.15)
            a = np.radians(np.arange(0, 360, 60) + rng.uniform(-6, 6))
            six = np.column_stack([x - 60 + row * r * 1.5 + np.cos(a) * w * 1.12, y + np.sin(a) * w * 1.12])
            low = edge(y) + rng.uniform(-26, 34) - 14 * row
            if low < top - 60:
                m = six.mean(0)
                mason.hull(model, np.vstack([np.column_stack([six, np.full(6, top)]), np.column_stack([six, low + rng.uniform(0, 16) + (six[:, 1] - m[1]) * rng.normal(0, .3)]), np.column_stack([m + (six - m) * .5, np.full(6, low - 10.)])]),
                           stuff, rng, bevel=5, inset=0, grain=24, chips=int(rng.random() < .4), hide=((1, 0, 0), (0, 0, 1)), low=300, high=900, light=.92 - .08 * row)
            y += w * 1.96


def crossing(hall, rng, lamps):
    """Layer 8. Three tunnels meet at the foot of a spire, and the outpost will stand where they do."""
    roof(hall, rng, lambda y: np.interp(y, [-1200, -640, -592, -474, -356, -330, -250, -170, -140, 0, 160, 330, 640, 1200], [420, 400, 250, 292, 262, 220, 240, 214, 330, 560, 590, 640, 540, 420]))
    pipes(hall, rng, -1240, -600, 500, lambda y, row: 190 + 90 * row + 60 * np.sin(y * .012))
    pipes(hall, rng, 650, 1240, 490, lambda y, row: 130 + 100 * row + 60 * np.sin(y * .015))
    for y, z, r, turn in ((-474, 142, 104, 10), (-250, 124, 74, 24)):
        mouth(hall, rng, y, z, r, 462, turn=turn)
    for y, high in ((-602, 170), (-352, 128), (-332, 60), (-150, 230), (-118, 330)):
        pipes(hall, rng, y, y + 1, 440 + 60 * (y > -200), lambda y, row: high + 60 * row, rows=2, r=30)
    for y, x, r, long, lean, colors in ((-566, 442, 13, 62, -.4, CYAN), (-590, 446, 9, 36, -.7, CYAN), (-376, 446, 11, 48, .3, CYAN), (-396, 436, 7, 26, -.1, CYAN), (-178, 452, 12, 58, .35, VIOLET), (-196, 440, 8, 30, 0, CYAN)):
        spire(hall, rng, (x, y, -6), (-.2, lean, 1), r, long, colors=colors, glow=.8)
    # The spire.
    spire(hall, rng, (540, 398, -20), (-.03, -.03, 1), 100, 560, glow=1.15, sides=5, belly=.34)
    for y, x, r, long, lean, colors in ((300, 500, 44, 236, -.24, CYAN), (494, 500, 50, 286, .22, CYAN), (340, 462, 25, 108, -.18, CYAN), (470, 452, 28, 128, .14, CYAN), (250, 486, 25, 132, -.36, VIOLET), (562, 486, 34, 196, .34, VIOLET), (616, 478, 20, 96, .5, CYAN),
                                         (214, 470, 14, 62, -.4, CYAN), (420, 446, 14, 52, .05, CYAN), (590, 446, 12, 46, .2, VIOLET)):
        spire(hall, rng, (x, y, -10), (-.12, lean, 1), r, long, colors=colors, glow=.78, sides=5 + int(r < 30))
    for y, lean in ((168, -30), (668, 40)):
        rib(hall, rng, [(560, y, -10), (556, y + lean * 1.4, 220), (520, y + lean, 430), (430, y - lean * 1.2, 650)], (50, 40, 34, 26), count=8, spur=.5)
    pipes(hall, rng, 230, 580, 610, lambda y, row: 34 + 26 * row + 14 * np.sin(y * .05), rows=2, r=34)
    lamps[0] = rig.key('hollows', .48, at=(380, 400, 330), aim=(-60, 10, 40), cone=(30, 62), color=0x8fd2ff)
    lamps += [rig.window('hollows', 392, 330, 380, 420, shadow=True), Lamp((420, 330, 250), 0x5ad0f5, 7 * rig.BALL, 26, role='A'),
              Lamp((520, -474, 200), 0x62b8f0, 5 * rig.BALL, 10, role='A'), Lamp((516, -250, 170), 0x62b8f0, 2.6 * rig.BALL, 10, role='A')]


# ── Layer 9 ────────────────────────────────────────────────────────────────

ECHO = Stuff(0x6f8ec8, glow=.30, vary=(2, .02, .03), line=.3, top=.4, warm=0, wear=0, finish=Finish('Wood'))


def echo(model, rng, at, high, *, yaw=0., box=0., faint=1., pack=0.):
    """What is left of somebody who worked here. It still does. `yaw` 0 looks at us, 90 looks to the left."""
    first = len(model.parts['point'])
    traveller(model, rng, (0, 0, 0), high, pack=pack)
    if box:
        mason.block(model, (-high * .24, 0, high * .44 + box), (box, box, box), ECHO, rng, bevel=2.4, inset=3, chips=0, hide=())
    pose(model, first, (0, 0, 0), mason.turn(yaw), at)
    for p, dye, shine in list(zip(model.parts['point'], model.parts['dye'], model.parts['glow']))[first:]:
        t = np.clip((p[:, 2] - at[2]) / high, 0, 1)
        lum = np.clip(dye.max(-1) / .25, .25, 1)
        dye[:] = mix(np.broadcast_to(linear(0x20285a), dye.shape), np.broadcast_to(linear(0x9cc4ff), dye.shape), t ** 1.4) * lum[:, None]
        shine[:] = (faint * (.03 + .60 * t ** 1.7) * lum).reshape(shine.shape)


def sorted_supplies(hall, rng, lamps):
    """Layer 9. The Echo keeps the stores in order. Nobody will say what the light is."""
    roof(hall, rng, lambda y: np.interp(y, [-1200, -640, -560, -180, -90, 160, 230, 420, 610, 660, 1200], [420, 440, 540, 560, 500, 520, 590, 650, 580, 470, 400]))
    pipes(hall, rng, -1240, -620, 500, lambda y, row: 210 + 90 * row + 50 * np.sin(y * .014))
    pipes(hall, rng, 668, 1240, 490, lambda y, row: 170 + 100 * row + 50 * np.sin(y * .013))
    # Shelves, and not one box out of line.
    for a in (-586, -466, -346, -226):
        mason.block(hall, (500, a, 182), (34, 7, 186), WOOD, rng, bevel=3, inset=0, chips=1, wonky=(.01, .02, .01), hide=())
    for z in (10, 100, 190, 280, 368):
        mason.block(hall, (500, -406, z - 5), (38, 192, 5), WOOD, rng, bevel=2.6, inset=0, chips=1, wonky=(.01, .0, .02), hide=())
    for row, z in enumerate((10, 100, 190, 280)):
        for col in range(3):
            m = -526 + col * 120
            if (row, col) in ((2, 2),):
                continue
            kind = (row + col) % 3
            if kind == 0:
                crate(hall, rng, (496, m, z), 33, 0)
            elif kind == 1:
                for k in (-1, 1):
                    crate(hall, rng, (490, m + k * 24, z), 20, 0)
                    crate(hall, rng, (490, m + k * 24, z + 40), 17, 0)
            else:
                for k in range(3):
                    mason.lathe(hall, (490, m - 32 + k * 32, z), [(13, 0, 1), (15, 8, 0), (15, 34, 0), (9, 42, 0), (7, 48, 0), (9, 54, 1), (0, 54, 0)], BONE.finished(Finish('Stone')), rng, sides=12)
    echo(hall, rng, (418, -296, 0), 172, yaw=64, box=17)  # Clear of the lamp post in front of it.
    for k in range(3):
        crate(hall, rng, (430, -148 + 4 * k, 40 * k), 20 - k, 5 * k)
    for y, x, r, long, lean in ((-612, 446, 14, 66, -.3), (-634, 452, 9, 38, -.6)):
        spire(hall, rng, (x, y, -6), (-.2, lean, 1), r, long, colors=VIOLET, glow=.6)
    # Every crystal leans towards the light.
    for y, x, r, long in ((196, 510, 46, 372), (236, 480, 30, 226), (276, 530, 34, 214), (322, 560, 20, 104), (378, 580, 17, 66), (440, 580, 16, 60), (500, 566, 24, 118), (546, 530, 36, 252), (596, 500, 52, 410), (644, 466, 32, 214), (180, 456, 17, 92), (560, 456, 16, 84), (300, 470, 12, 50), (520, 470, 14, 60)):
        way = np.array([.30, np.clip((404 - y) * .0040, -.62, .62), 1.])
        spire(hall, rng, (x, y, -10), way, r, long, colors=DEEP, glow=.10, sides=5 + int(r < 26))
    for y, lean in ((158, -40), (672, 44)):
        rib(hall, rng, [(560, y, -10), (556, y + lean * 1.5, 220), (520, y + lean, 430), (430, y - lean * 1.4, 650)], (54, 42, 36, 26), count=8, spur=.6)
    lamps[0] = rig.key('hollows', .8, at=(620, 400, 420), aim=(-60, 10, 40), cone=(30, 62), color=0xd9ccff)
    lamps += [rig.window('hollows', 400, 330, 400, 460, share=1.5, color=0xcfc4ff, shadow=True), Lamp((372, -318, 190), 0x86b4ff, 2.2 * rig.BALL, 14, role='A')]


def tone(pale):
    """Far stone. The deeper it stands in the haze, the less it differs from it."""
    return Stuff(BASALT.base, BASALT.odd, vary=(5, .03, .05), line=.26, top=.24, glow=pale, finish=Finish('Rock'), polished=.7)


def curtain(made, rng, x, low, high, *, y0=-700., y1=1000., r=19., pale=0., rows=2, cool=0x8f8cc8):
    """Far columns, cheap ones. Everything is given as it is seen on the back wall: they stand up to `low(y)` and hang down
    to `high(y)`, and None leaves the place open."""
    s = (x + 2600) / 3160
    r = r * s
    point, normal, dye, quads, tris = [], [], [], [], []
    dark, light = linear(BASALT.base) * .8, linear(cool)

    def prism(m, front, z0, z1, w, up):
        a = np.radians(np.arange(0, 360, 60) + rng.uniform(-7, 7))
        six = np.column_stack([front + np.cos(a) * w * 1.1, m + np.sin(a) * w * 1.1])
        tilt = rng.normal(0, .16) * w
        end = (z1 if up else z0) + tilt * np.sin(a) - (.22 if up else -.22) * w * np.cos(a)
        tint = rng.uniform(.82, 1.12)
        for k in range(6):
            q = (k + 1) % 6
            n = np.array([np.cos((a[k] + a[q] + 2 * np.pi * (q == 0)) / 2), np.sin((a[k] + a[q] + 2 * np.pi * (q == 0)) / 2), 0])
            if n[0] > .3:
                continue
            cut = .10 * w * (1 if up else -1)
            for (e0, t0), (e1, t1) in (((None, -cut), (None, 0)), ((0, 0), (None, -cut))):
                za = [(end[c] + t0) if e0 is None else (z0 if up else z1) for c in (k, q)]
                zb = [end[c] + t1 for c in (k, q)]
                base = len(point)
                point.extend([(*six[k], za[0]), (*six[q], za[1]), (*six[q], zb[1]), (*six[k], zb[0])])
                normal.extend([n] * 4)
                edge = e0 is None
                shade = tint * (.80 + .34 * max(-n[0], 0) + .16 * n[1])
                for zz in (*za, *zb):
                    near = np.exp(-abs(zz - end[k]) / (3.2 * w))
                    c = dark * (.72 + .42 * near)
                    dye.append((c * .45 + light * .55 if edge else c) * shade)
                quads.append((base, base + 1, base + 2, base + 3))
        # A broken point. Flat heads would look like a city.
        tip = np.array([front + rng.uniform(-.3, .3) * w, m + rng.uniform(-.5, .5) * w, end.mean() + (1 if up else -1) * w * rng.uniform(.7, 2.1)])
        for k in range(6):
            q = (k + 1) % 6
            a0, a1 = np.array([*six[k], end[k]]), np.array([*six[q], end[q]])
            n = np.cross(a1 - a0, tip - a0)
            n = n / np.linalg.norm(n) * (1 if up else -1)
            if n[0] > .25:
                continue
            base = len(point)
            point.extend([a0, a1, tip])
            normal.extend([n] * 3)
            shade = tint * (.55 + .40 * max(-n[0], 0) + .30 * max(n[2], 0) + .22 * n[1])
            dye.extend([(dark * .55 + light * .45) * shade, (dark * .55 + light * .45) * shade, (dark * .2 + light * .8) * shade])
            tris.append((base, base + 1, base + 2))
    for row in range(rows):
        y = beyond(y0, 0, x)[0] + (row % 2) * r
        while y < beyond(y1, 0, x)[0]:
            w = r * rng.uniform(.86, 1.14)
            for up, line in ((True, low), (False, high)):
                e = line(60 + (y - 60) / s) if line else None
                if e is not None:
                    e = beyond(0, e + (15 * row if up else -15 * row) + rng.uniform(-6, 6), x)[1]
                    if up and e > -14 or not up and e < beyond(0, 600, x)[1]:
                        prism(y, x + row * r * 1.5 + rng.uniform(-.1, .1) * r, -20 if up else e, e if up else beyond(0, 640, x)[1], w, up)
            y += w * 1.95
    if not quads:
        return
    p, n = np.array(point), np.array(normal, np.float64)
    faces = [np.array(tris), np.array(quads)]
    for f in faces:
        a = p[f]
        turned = np.einsum('ij,ij->i', np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), n[f[:, 0]]) < 0
        f[turned] = f[turned][:, ::-1]
    made.join(*faces, point=p, normal=n / np.linalg.norm(n, axis=1)[:, None], dye=np.array(dye), glow=pale, wear=0, finish=Finish('Rock'), polished=.7)


def shore(made, rng, high=346., pale=.17, *, x=2450., to=None, count=130, rise=34.):
    """The other side of the black lake: a crowd of splinters. They may all lean `to` one place."""
    point, normal, dye, tris = [], [], [], []
    dark, light = linear(0x2c3064), linear(0x8f93e0)
    for y in np.linspace(-900, 1050, count):
        y = y + rng.uniform(-8, 8)
        near = np.exp(-((y - to) / 120) ** 2) if to is not None else .4
        big = rng.random() ** 3
        fy, fz = beyond(y, high + rng.uniform(-8, 5) + rise * big * (1 - .8 * near) + (24 * min(abs(y - to) / 300, 1.6) if to is not None else 9 * np.sin(y * .012)), x)
        lean = np.clip((to - y) / 420, -.7, .7) if to is not None else rng.normal(0, .14)
        w, long = rng.uniform(24, 40) * (1 + .5 * big), fz + 70
        tip = np.array([x + rng.uniform(-40, 40), fy, fz])
        a = np.radians(np.arange(0, 360, 72) + rng.uniform(0, 60))
        foot = np.column_stack([tip[0] + np.cos(a) * w, fy - lean * long + np.sin(a) * w, np.full(5, -70.)])
        waist = foot + (tip - foot) * rng.uniform(.52, .74, 5)[:, None] + np.column_stack([np.cos(a), np.sin(a), a * 0]) * w * .42
        for k in range(5):
            q = (k + 1) % 5
            for f, t in (((foot[k], foot[q], waist[q]), (0, 0, .6)), ((foot[k], waist[q], waist[k]), (0, .6, .6)), ((waist[k], waist[q], tip), (.6, .6, 1))):
                f = np.array(f)
                n = np.cross(f[1] - f[0], f[2] - f[0])
                n /= np.linalg.norm(n)
                n = n * np.sign(n[:2] @ np.array([np.cos((a[k] + a[k] + 1.2566) / 2), np.sin((a[k] + a[k] + 1.2566) / 2)]) or 1)
                if n[0] > .2:
                    continue
                base = len(point)
                point.extend(f)
                normal.extend([n] * 3)
                shade = .62 + .46 * max(-n[0], 0) + .30 * n[1]
                dye.extend([(dark + (light - dark) * c ** 2.4) * shade for c in t])
                tris.append((base, base + 1, base + 2))
    p, n, f = np.array(point), np.array(normal), np.array(tris)
    a = p[f]
    turned = np.einsum('ij,ij->i', np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), n[f[:, 0]]) < 0
    f[turned] = f[turned][:, ::-1]
    made.join(f, np.zeros((0, 4), int), point=p, normal=n, dye=np.array(dye), glow=pale, wear=0, finish=Finish('Crystal'), polished=.5)


def far_light(rng, layer):
    """Whatever it is, the crystals have been looking at it for a very long time."""
    made = Model(f'DeepFar{layer:02d}')
    lake(made, rng, 640, 2560, -2200, 2300, wave=.8)
    at = (404, 424)
    for x, pale, half, rise in ((1250, .015, 236, 1.5), (1800, .05, 172, 1.7), (2380, .12, 112, 2.0)):
        # It lies in a cleft between the columns.
        curtain(made, rng, x, lambda y: min(262 + 30 * np.sin(y * .02 + x) + rise * max(abs(y - at[0]) - half, 0), 340 + x * .05 + 44 * np.sin(y * .023 + x)) if abs(y - at[0]) > half - 30 else None,
                lambda y: max(596 + 14 * np.sin(y * .03 + x) - .55 * max(abs(y - at[0]) - half * .7, 0), 520 + .012 * x), pale=pale)
    for x, n, size, pale in ((800, 9, .8, 0), (1080, 11, 1., .02), (1560, 13, 1.25, .05), (2080, 15, 1.5, .10)):
        y0, z0 = beyond(*at, x)
        for y in np.linspace(-500 - x * .2, 1100 + x * .3, n):
            y = y + rng.uniform(-50, 50)
            r = rng.uniform(24, 44) * size
            gap = abs(y - y0) / (330 + .1 * x)
            spire(made, rng, (x + rng.uniform(-60, 60), y, -16), (.12, np.clip((y0 - y) / 520, -.95, .95), 1), r, r * rng.uniform(4.2, 6.) * np.clip(.30 + gap, .30, 1.15), colors=DEEP, glow=.06 + pale * 1.6, dim=.10 + pale * 2)
    shore(made, rng, 350, .20, to=at[0], rise=46)
    heaven(made, at, (0x1a1842, 0x5a4fc0, 0xfff6ff), wide=640, tall=430, glow=2.5, core=(.27, .37), streaks=.62, seed=5)
    return made


# ── Layer 10 ───────────────────────────────────────────────────────────────

CANVAS = ((0, 0x2a2438), (.35, 0x6b5f74), (.75, 0xa79aa6), (1, 0xd6c8c4))


def canvas(model, rng, a, b, c, d, *, sag=9., torn=0., glow=0., lamp=None, rows=22, cols=14):
    """A strip of tent cloth between two edges: a to b on top, c to d below. Its lower end may be torn."""
    a, b, c, d = (np.asarray(p, np.float64) for p in (a, b, c, d))
    u, v = np.meshgrid(np.linspace(0, 1, cols), np.linspace(0, 1, rows))
    cut = 1 - torn * (.45 + .55 * np.abs(np.sin(u * 7.3 + rng.uniform(0, 6)))) * rng.uniform(.8, 1.1)
    w = v * cut
    top, low = a + (b - a) * u[..., None], c + (d - c) * u[..., None]
    p = top + (low - top) * w[..., None]
    p[..., 2] -= sag * np.sin(np.pi * np.clip(w, 0, 1)) + 1.5 * np.sin(u * 13 + v * 3)
    p[..., 0] += 2.4 * np.sin(u * 11 + rng.uniform(0, 6)) * w
    lum = .52 + .20 * np.sin(u * 11 + 1) * w - .22 * w + .16 * noise.fbm(p.reshape(-1, 3) * .035, 3, int(rng.integers(1000))).reshape(u.shape) + .30 * step(.93, 1., v) * (torn > 0)
    dye = scale(CANVAS, np.clip(lum, 0, 1).ravel()).reshape(rows, cols, 3)
    shine = np.zeros(u.shape)
    if lamp is not None:
        near = np.exp(-(np.linalg.norm(p - np.asarray(lamp), axis=-1) / 62) ** 2)
        dye = mix(dye, np.broadcast_to(linear(0xffa04a), dye.shape), .75 * near)
        shine = glow * near
    props.panel(model, p, dye=dye, glow=shine.ravel(), wear=0, thick=2.4, fabric=Fabric('Canvas', wear=min(1., torn)))


def flag(model, rng, foot, high, lean, *, cloth=0x8a3340, wide=96., long=64.):
    """Somebody put it up so that the others would find the way back."""
    foot = np.asarray(foot, np.float64)
    top = foot + np.array([-6, lean * high, high])
    tube(model, rng, [foot - (0, 0, 8), foot * .5 + top * .5 + (0, 3, 0), top], [5.4, 4.8, 4.2], WOOD, sides=7)
    mason.lathe(model, top, [(6, -4, 0), (7, 3, 1), (4, 9, 0), (0, 24, 0)], IRON, rng, sides=7, lean=(0, lean))
    u, v = np.meshgrid(np.linspace(0, 1, 64), np.linspace(0, 1, 44))
    pole = top + (foot - top) * (.04 + v * long / high)[..., None]
    reach = wide * (1 - .30 * np.abs(np.sin(v * 9.4)) * step(.55, 1, u) - .28 * v * (np.sin(v * 21) > .2))
    p = pole + np.stack([-5 - 7 * np.sin(u * 6.2) * u, reach * u * .86, -reach * u ** 1.5 * .52 + 3 * np.sin(u * 7 + v * 2)], -1)
    lum = .55 + .38 * np.cos(u * 6.2 + .6) * u - .1 * v
    base = linear(cloth)
    dye = base * np.clip(lum, .12, 1.2)[..., None]
    mark = (np.abs(u - .44) / .20 + np.abs(v - .5) / .36)
    dye = np.where(((mark < 1) & (mark > .62) | (mark < .30))[..., None], linear(0xc9b48e) * np.clip(lum, .2, 1.2)[..., None], dye)
    # Its rim is cold: the crystals shine on it from behind.
    rim = np.maximum(step(.93, 1, u), step(.05, 0, v))
    dye = mix(dye, np.broadcast_to(linear(0x9ad8ff), dye.shape), .75 * rim)
    props.panel(model, p, dye=dye, glow=(.30 * rim).ravel(), wear=0, thick=2.2, fabric=Fabric('WashedLinen', axis='y'))


def lost_camp(hall, rng, lamps):
    """Layer 10. An expedition that is not ours. The lamp still burns, and the log ends in the middle of a sentence."""
    roof(hall, rng, lambda y: np.interp(y, [-1200, -640, -560, -400, -250, -170, -60, 160, 240, 420, 600, 660, 1200], [420, 420, 390, 330, 380, 440, 530, 500, 560, 610, 560, 450, 400]))
    pipes(hall, rng, -1240, -570, 500, lambda y, row: 170 + 90 * row + 60 * np.sin(y * .012 + 1))
    pipes(hall, rng, -238, -120, 520, lambda y, row: 210 + 90 * row, rows=3)
    pipes(hall, rng, 660, 1240, 490, lambda y, row: 150 + 100 * row + 60 * np.sin(y * .015))
    # One big way into the dark. The same three people walk out of it every night.
    mouth(hall, rng, -400, 158, 138, 462, count=11, band=44, high=1.10, turn=8)
    for x, y, z, faint in ((560, -446, 14, .9), (660, -404, 6, .62), (764, -430, -2, .40)):
        echo(hall, rng, (x, y, z), 150, yaw=30, faint=faint, pack=1.)
    for k in range(5):
        ring(hall, rng, SLAB, 470 + 70 * k, -400, 158 - 7 * k, 122, 20, 68, 3, span=(238, 302), high=1.1, chips=0, inset=0, hide=())
    cluster(hall, rng, (446, -590, 0), 26, 150, count=5, lean=(-.1, -.1), glow=.95)
    for x, y in ((404, -548), (396, -300), (412, -262)):
        # Splinters. They have moved since yesterday.
        spire(hall, rng, (x, y, -3), (-.3, rng.uniform(-.6, .6), 1), 7, 26, colors=CYAN, glow=.8)
    # The camp.
    for y in range(5):
        mason.rock(hall, (560 + 8 * (y % 2), 250 + y * 88, 6), (30, 50, 20 + 9 * (y % 3)), BASALT, rng, cuts=8, grain=0)
    lamp = (452, 388, 30)
    ridge = [np.array(q, np.float64) for q in ((506, 268, 186), (500, 374, 168), (496, 470, 132), (500, 548, 74))]
    front = [np.array(q, np.float64) for q in ((436, 262, 4), (428, 352, 4), (430, 478, 4), (446, 556, 3))]
    back = [np.array(q, np.float64) for q in ((574, 262, 4), (572, 370, 4), (570, 478, 4), (566, 556, 3))]
    for k, (p, r) in enumerate(((ridge, 4.6),)):
        tube(hall, rng, [ridge[0] + (0, -20, 6), *ridge[1:3], ridge[3] + (0, 14, -10)], [r, r, r, r], WOOD, sides=7)
    for k in range(4):
        for end in (front, back):
            tip = ridge[k] + (ridge[k] - end[k]) * .13
            tube(hall, rng, [end[k] - (0, 0, 8), (end[k] + ridge[k]) / 2 + (0, 2, 0), tip], [4.4, 4., 3.6], WOOD, sides=6)
    line = lambda pts, t: np.array([np.interp(t, np.linspace(0, 1, 4), [q[i] for q in pts]) for i in range(3)])
    for t0, t1, torn in ((0, .20, 0), (.20, .33, .30), (.36, .43, .72), (.56, .64, .80), (.65, .82, .34), (.82, 1, .06)):
        canvas(hall, rng, line(ridge, t0) + (-3, 0, 3), line(ridge, t1) + (-3, 0, 3), line(front, t0), line(front, t1), torn=torn, sag=8, glow=.34, lamp=lamp)
    for t0, t1, torn in ((0, .34, 0), (.34, .62, .12), (.62, 1, 0)):
        canvas(hall, rng, line(ridge, t0) + (3, 0, 3), line(ridge, t1) + (3, 0, 3), line(back, t0), line(back, t1), torn=torn, sag=10, glow=.62, lamp=lamp)
    for a, b in ((ridge[0] + (0, -18, 4), (470, 196, 0)), (ridge[3] + (0, 10, 0), (452, 622, 0))):
        tube(hall, rng, [a, (np.asarray(a) + b) / 2 + (0, 0, -7), b], [1.8] * 3, Stuff(0x9a8a78, line=0, finish=Fabric('Cord')), sides=5)
    lantern(hall, rng, (446, 388, 6), 1.15)
    bundle(hall, rng, (440, 316, 0), 50, 36, spin=12)
    crate(hall, rng, (462, 612, 0), 22, 18)
    crate(hall, rng, (436, 576, 0), 15, -14)
    # The log lies open on the crate.
    for s in (-1, 1):
        mason.block(hall, (452, 610 + s * 9, 47), (12, 9, 1.6), Stuff(0xc9bca4, line=.2, vary=(1, .01, .02), finish=Finish('Rawhide')), rng, spin=(18, 0, s * -9), bevel=.8, inset=0, chips=0, hide=())
    first = len(hall.parts['point'])
    mason.lathe(hall, (0, 0, 0), [(0, -46, 0), (12, -46, 1), (14, 0, 0), (12, 46, 1), (0, 46, 0)], Stuff(0x59506e, 0x4f4a68, line=.2, finish=Fabric('MilledWool', axis='y')), rng, sides=11)
    pose(hall, first, (0, 0, 0), mason.turn(8, 0, 90), (470, 452, 12))
    flag(hall, rng, (528, 232, 0), 372, .10, wide=112, long=74)
    for y, lean in ((150, -34), (668, 40)):
        rib(hall, rng, [(560, y, -10), (556, y + lean * 1.4, 220), (520, y + lean, 430), (430, y - lean * 1.2, 650)], (50, 40, 34, 26), count=8, spur=.5)
    lamps[0] = rig.key('hollows', .55, at=(700, 420, 470), aim=(-60, 10, 40), cone=(28, 58))
    lamps += [rig.window('hollows', 400, 380, 380, 320, share=.7, shadow=True), Lamp((430, 388, 46), 0xffa04a, 13 * rig.BALL, 9, role='F'),
              Lamp((420, -560, 120), 0x4fd0f8, 5.5 * rig.BALL, 16, role='A')]


def far_tunnels(rng, layer):
    """From here one can see four more tunnels, and black water below a bridge that nobody built."""
    made = Model(f'DeepFar{layer:02d}')
    lake(made, rng, 640, 2300, -2200, 2300, wave=.8)
    holes = ((1500, 268, 322, 40), (1500, 566, 306, 46), (1900, 372, 396, 37), (1900, 484, 408, 33))
    for x, pale, base in ((1500, .03, 372), (1900, .08, 462)):
        s = (x + 2600) / 3160
        for hx, y, z, r in holes:
            if hx == x:
                fy, fz = beyond(y, z, x)
                ring(made, rng, tone(pale + .05), x - 96, fy, fz, r * s, 15 * s, 90, 9, high=1.12, chips=0, inset=0, grain=0, bevel=4)
                q, a = np.meshgrid(np.linspace(0, 1, 7), np.linspace(0, 2 * np.pi, 25))
                dye = scale(((0, 0xd2c8ff), (.35, 0x8a7cf0), (1, 0x1a1746)), q.ravel()).reshape(*q.shape, 3)
                props.sheet(made, np.stack([np.full_like(q, x - 44), fy + np.cos(a) * q * r * s, fz - .25 * r * s + np.sin(a) * q * r * s * 1.4], -1), dye=dye, glow=(.75 * (1 - .8 * q)).ravel(), wear=0, rough=1)
        mine = [h for h in holes if h[0] == x]
        curtain(made, rng, x, lambda y: min([base + 34 * np.sin(y * .017 + x)] + [h[2] - h[3] * 1.3 for h in mine if abs(y - h[1]) < h[3] * 1.12]), None, pale=pale)
        curtain(made, rng, x + 60, lambda y: base + 34 * np.sin(y * .017 + x) if any(abs(y - h[1]) < h[3] * 1.3 for h in mine) else None, None, pale=pale, rows=1)
    curtain(made, rng, 1700, None, lambda y: 556 + 26 * np.sin(y * .021), pale=.05)
    for i in range(15):
        # The bridge.
        y = 100 + i * 66
        t = np.pi * i / 14
        mason.block(made, (1180, y, 86 + 46 * np.sin(t)), (40, 32, 12), tone(.02), rng, spin=(0, 0, 13 * np.cos(t)), inset=0, grain=0, chips=int(rng.random() < .3), hide=())
        if i % 4 == 1:
            mason.block(made, (1190, y, 20 + 23 * np.sin(t)), (24, 15, 60 + 23 * np.sin(t)), tone(.02), rng, inset=0, grain=0, chips=0, hide=())
    heaven(made, (420, 500), (0x1a1a48, 0x5a55c4, 0xb4aefc), wide=1000, tall=420, glow=1.2)
    return made


# ── Layer 11 ───────────────────────────────────────────────────────────────

def water(model, rng, top, foot, wide, *, strands=5, seed=0, rows=70, cols=60, bow=30., spread=1.15, foam=.08):
    """Black glass that falls. Only a few strands of it are bright, and there is foam where it breaks."""
    top, foot = np.asarray(top, np.float64), np.asarray(foot, np.float64)
    u, v = np.meshgrid(np.linspace(-1, 1, cols), np.linspace(0, 1, rows))
    drop = np.where(v < .10, 0, (v - .10) / .90)
    run = np.clip(v / .10, 0, 1)
    ragged = 1 + .10 * np.sin(v * 7 + seed) * np.sign(u) * drop + .06 * np.sin(v * 17 + seed * 2 + 2 * u)
    x = top[0] + 40 * (1 - run) - bow * np.sin(np.clip(drop * 1.5, 0, 1) * np.pi / 2) + (foot[0] - top[0] + bow) * drop ** 1.4
    y = top[1] + (foot[1] - top[1]) * drop + u * wide / 2 * (1 + (spread - 1) * drop) * ragged
    z = top[2] + (foot[2] - top[2]) * drop ** 1.12
    # Broad folds of glass, and a few thin strands on their crests.
    fold = 7 * np.sin(u * 5.1 + seed + .5 * np.sin(v * 5)) + 4 * np.sin(u * 12.7 + 2 * seed + .8 * np.sin(v * 4 + 1))
    sheen = np.clip(.5 + .5 * np.sin(u * 5.1 + seed + .5 * np.sin(v * 5) + .9), 0, 1) ** 3
    bright = np.zeros_like(u)
    for k in range(strands):
        c = -1 + 2 * (k + .5) / strands + rng.uniform(-.12, .12)
        middle = c + .05 * np.sin(v * rng.uniform(3, 6) + rng.uniform(0, 6))
        w = rng.uniform(.016, .040) * (1 + .8 * np.sin(v * rng.uniform(5, 9) + k) ** 2)
        a, b = rng.uniform(-.2, .45), rng.uniform(.55, 1.2)
        line = np.exp(-((u - middle) / w) ** 2) * step(a - .16, a + .16, v) * step(b + .2, b - .2, v)
        fold += 4 * line
        bright = np.maximum(bright, rng.uniform(.45, 1.) * line)
    x = x - fold * (.35 + .65 * run)
    rim = step(.86, 1., np.abs(u)) * (.35 + .3 * np.sin(v * 13 + seed))
    lip = np.exp(-((v - .115) / .022) ** 2) * (.45 + .55 * np.sin(u * 19 + seed) ** 2) + step(1 - foam, 1., v + .03 * np.sin(u * 21 + seed)) * (.55 + .45 * np.sin(u * 27 + v * 30 + seed))
    lum = np.clip(np.maximum(bright, np.maximum(rim, lip)), 0, 1)
    dye = mix(np.broadcast_to(linear(0x070a18), (*u.shape, 3)), np.broadcast_to(linear(0x33458c), (*u.shape, 3)), .75 * sheen * (.5 + .5 * v))
    dye = mix(dye, np.broadcast_to(linear(0xcfe2ff), (*u.shape, 3)), lum)
    props.sheet(model, np.stack([x, y, z], -1), dye=dye, glow=(.05 * sheen + .50 * lum ** 1.5).ravel(), wear=0, thick=2., finish=Finish('Water', wear=1.))


def foam(model, rng, x, y, z, wide, count, size=(7, 17)):
    for _ in range(count):
        a = np.clip(rng.normal(0, .42), -.8, .8)
        r = rng.uniform(*size) * (1 - .4 * min(abs(a), 1))
        mason.lathe(model, (x + rng.uniform(-12, 9), y + a * wide / 2, z - 2), [(r, 0, 0), (r * .92, r * .34, 0), (r * .6, r * .62, 0), (0, r * .74, 0)], Stuff(0xd3e2ff, vary=(2, .01, .02), line=0, top=.1, glow=.26, wear=0, finish=Finish('Water'), polished=.7), rng, sides=9, wobble=.12)


def nest(model, rng, at, r, *, sticks=46):
    """Bones, splinters and somebody's spears, pushed into each other."""
    x, y, z = at
    for k in range(sticks):
        a = 2 * np.pi * k / sticks + rng.uniform(-.1, .1)
        lift = rng.uniform(-.55, .30) * r
        q = r * rng.uniform(.84, 1.08) * (1 + .22 * lift / r)
        p = np.array([x + np.cos(a) * q * .8, y + np.sin(a) * q, z + lift])
        way = np.array([-np.sin(a) * .8, np.cos(a), rng.uniform(-.42, .42)]) + np.array([np.cos(a), np.sin(a), 0]) * rng.uniform(-.1, .5)
        way /= np.linalg.norm(way)
        long = r * rng.uniform(.5, 1.05)
        tube(model, rng, [p - way * long, p + (np.cos(a) * 5, np.sin(a) * 5, rng.uniform(-5, 3)), p + way * long], [rng.uniform(1.8, 2.6), rng.uniform(3.4, 5.4), 1.8], (BONE, WOOD, BONE, RIBS)[k % 4], sides=5)
    mason.lathe(model, (x, y, z - r * .55), [(r * .25, -r * .30, 0), (r * .72, -r * .05, 0), (r * .92, r * .42, 0), (r * .80, r * .55, 0), (r * .2, r * .30, 0)], NIGHT.finished(Finish('Soil')), rng, sides=14)


def stalker(model, rng, at, size, *, look=0., color=0x8ff2ff, tilt=0.):
    """Two eyes, two ears, and a back that is as black as the hall."""
    x, y, z = at
    h = size
    c = Clay((x - 1.2 * h, y - 1.6 * h, z - 1.0 * h), (x + 2.2 * h, y + 1.6 * h, z + 1.6 * h), h * .085)
    a = lambda dx, dy, dz: np.array([x + dx * h, y + dy * h, z + dz * h], np.float64)

    def limb(p0, p1, r0, r1, part=0, melt=.25):
        low, high_ = np.minimum(p0, p1) - max(r0, r1) * h - 6, np.maximum(p0, p1) + max(r0, r1) * h + 6
        c.add(lambda p: capsule(p, p0, p1, r0 * h, r1 * h), low, high_, part, melt=melt * h)
    limb(a(0, 0, 0), a(-.55, look * .3, -.16), .46, .24)
    limb(a(.3, -look * .2, -.1), a(1.4, -look * .8, .1), .5, .66)
    for s in (-1, 1):
        limb(a(.05, s * .30, .28), a(.28, s * .58, .92), .20, .115, melt=.1)
    c.erode(h * .05, .06, 2, 3)
    model.clay(c, {0: Paint(0x06060d, 0x12121f, 0x34344e, jitter=0, edge=.5, wear=0, finish=Finish('Fur', axis='x'))})
    for s in (-1, 1):
        q, t = np.meshgrid(np.linspace(0, 1, 6), np.linspace(0, 2 * np.pi, 21))
        py, pz = np.cos(t) * q * h * .17, np.sin(t) * q * h * .10
        lean = s * .42 + tilt
        dye = mix(np.broadcast_to(linear(color), (*q.shape, 3)), np.broadcast_to(linear(0xf4ffff), (*q.shape, 3)), np.clip(1.1 - 1.4 * q, 0, 1))
        props.sheet(model, np.stack([x - h * .47 + q * 2, y + look * h * .12 + s * h * .235 + py * np.cos(lean) - pz * np.sin(lean), z + h * .10 + py * np.sin(lean) + pz * np.cos(lean)], -1), dye=dye, glow=1.7, wear=0, rough=1)


def blackwater(hall, rng, lamps):
    """Layer 11. The Blackwater falls out of the dark, and something nests above the way out."""
    roof(hall, rng, lambda y: np.interp(y, [-1200, -660, -600, -560, -480, -340, -260, -210, -60, 160, 250, 290, 530, 580, 660, 1200], [420, 400, 470, 556, 578, 578, 566, 500, 560, 480, 520, 600, 600, 520, 460, 400]))
    pipes(hall, rng, -1240, -590, 500, lambda y, row: 190 + 95 * row + 60 * np.sin(y * .013))
    pipes(hall, rng, 640, 1240, 490, lambda y, row: 170 + 100 * row + 60 * np.sin(y * .015))
    # The fall. It comes over the lip in one piece, and light stands behind it.
    y0 = -408
    pipes(hall, rng, y0 - 176, y0 - 96, 486, lambda y, row: 150 + 60 * row + .9 * (y0 - 96 - y), rows=3, r=31)
    pipes(hall, rng, y0 + 118, y0 + 236, 486, lambda y, row: 96 + 58 * row + .8 * (y - y0 - 118), rows=3, r=31)
    pipes(hall, rng, y0 - 90, y0 + 120, 540, lambda y, row: 34 + 20 * row + 10 * np.sin(y), rows=2, r=30)
    water(hall, rng, (500, y0 - 6, 578), (412, y0 + 10, 4), 138, strands=5, seed=1, bow=34, spread=1.34, rows=90, cols=72)
    water(hall, rng, (520, y0 + 104, 584), (446, y0 + 112, 60), 34, strands=2, seed=4, bow=20, spread=1.1, cols=22)
    water(hall, rng, (446, y0 + 114, 96), (404, y0 + 104, 4), 52, strands=2, seed=6, bow=10, spread=1.2, cols=22, rows=40)
    water(hall, rng, (524, y0 - 108, 580), (428, y0 - 112, 4), 24, strands=1, seed=8, bow=30, spread=1.3, cols=16)
    foam(hall, rng, 418, y0 - 112, 6, 46, 6, (5, 10))
    foam(hall, rng, 388, y0 + 10, 6, 236, 40, (9, 20))
    foam(hall, rng, 440, y0 + 112, 92, 56, 7, (5, 9))
    # The pool.
    q, a = np.meshgrid(np.linspace(0, 1, 12), np.linspace(0, 2 * np.pi, 49))
    px, py = 412 + np.sin(a) * 40 * q, y0 + 14 + np.cos(a) * 168 * q
    wave = np.exp(-((np.hypot((px - 398) * 1.8, py - y0 - 16) % 34 - 17) / 3.4) ** 2) * step(170, 40, np.hypot(px - 398, py - y0 - 16))
    dye = mix(np.broadcast_to(linear(0x05070f), (*q.shape, 3)), np.broadcast_to(linear(0x9fc0f0), (*q.shape, 3)), .55 * wave)
    props.sheet(hall, np.stack([px, py, np.full_like(px, 5.)], -1), dye=dye, glow=(.16 * wave).ravel(), wear=0, thick=1., finish=Finish('Water', wear=1.))
    for k in range(17):
        t = np.pi + np.pi * (k + .5) / 17
        mason.rock(hall, (412 + np.sin(t) * 39, y0 + 14 + np.cos(t) * 178, 2), (15, 22, 10 + 4 * rng.random()), BASALT, rng, cuts=8, bevel=3)
    for y, x, r, long, lean in ((-612, 450, 22, 130, -.3), (-640, 446, 13, 66, -.5), (-216, 456, 16, 84, .25), (-196, 446, 9, 40, .4)):
        spire(hall, rng, (x, y, -8), (-.15, lean, 1), r, long, colors=CYAN, glow=.7)
    # The way out, and those who live above it.
    mouth(hall, rng, 392, 132, 106, 466, count=10, band=40, turn=14)
    pipes(hall, rng, 176, 262, 500, lambda y, row: 250 + 50 * row + 1.2 * (250 - y), rows=3)
    pipes(hall, rng, 530, 660, 500, lambda y, row: 236 + 50 * row + 1.2 * (y - 530), rows=3)
    roof(hall, rng, lambda y: 286, x=600, y0=250, y1=540, r=36, top=372)
    for y in np.arange(262, 540, 62):
        mason.rock(hall, (500, y, 290 + 9 * np.sin(y)), (56, 40, 26), BASALT, rng, cuts=9, bevel=5)
    nest(hall, rng, (468, 318, 336), 66)
    nest(hall, rng, (476, 492, 352), 82, sticks=54)
    nest(hall, rng, (520, 404, 426), 54, sticks=38)
    stalker(hall, rng, (470, 494, 384), 62, look=-.5)
    stalker(hall, rng, (610, 372, 96), 70, look=.2, tilt=.05)
    lamps[0] = rig.key('hollows', .55, at=(650, -300, 560), aim=(-60, -60, 40), cone=(28, 58), color=0xb9c8ff)
    lamps += [rig.window('hollows', y0, 330, 420, 460, share=1.4, color=0xb4c4ff, shadow=True), Lamp((396, -596, 120), 0x4fd0f8, 4 * rig.BALL, 16, role='A'),
              rig.window('hollows', 392, 470, 280, 160, share=1.), Lamp((372, 440, 290), 0x9a90ff, 5 * rig.BALL, 20, role='A')]


def far_water(rng, layer):
    """Where the river comes from there is light. It falls from ledge to ledge, a long way."""
    made = Model(f'DeepFar{layer:02d}')
    lake(made, rng, 640, 2560, -2300, 2300, wave=.8)
    for x, pale, half in ((1150, .015, 250), (1720, .06, 225), (2320, .13, 195)):
        # Two clefts: one behind the fall, one behind the nests.
        away = lambda y: min(abs(y + 398) - half, abs(y - 400) - half * .8)
        curtain(made, rng, x, lambda y: 250 + 26 * np.sin(y * .02 + x) + 1.5 * max(away(y), 0) if away(y) > -30 else None, lambda y: 596 + 12 * np.sin(y * .03 + x) - .6 * max(away(y) + half * .4, 0), pale=pale, y0=-900, y1=900)
    for x, wy, wide, top in ((1400, -300, 52, 440), (1900, -480, 60, 500)):
        c, z = beyond(wy, top, x)
        water(made, rng, (x, c, z), (x - 50, c, -6), wide * 1.4, strands=6, seed=int(x), rows=40, cols=30)
        curtain(made, rng, x + 60, lambda y: top - 14, None, y0=wy - 46, y1=wy + 46, pale=x / 26000)
    shore(made, rng, 344)
    heaven(made, (-398, 440), (0x14163a, 0x6470d4, 0xf0f4ff), wide=760, tall=520, glow=2.1, core=(.50, .62), also=((400, 480), 420, 400))
    return made


# ── Layer 12 ───────────────────────────────────────────────────────────────

GUM = Paint(0x0d0716, 0x3a2140, 0x9a6fa4, jitter=.0, edge=.5, wear=0, finish=Finish('Skin'), polished=.30)
FLESH = Paint(0x0c0618, 0x34194a, 0xa477d8, jitter=.0, edge=.6, wear=0, finish=Finish('Skin'), polished=.34)
TOOTH = Stuff(0x5e5670, 0x6d6078, vary=(5, .03, .06), line=.55, top=.3, finish=Finish('Bone'), polished=.22)
MAW = (392., 268., 178., 200.)


def maw(model, rng):
    """It is not a cave. It has gums, it has teeth, and behind them it goes on in rings."""
    y0, z0, a, b = MAW

    def bow(t, q=1.):
        # A mouth that grins a little to one side.
        return np.array([y0 + np.cos(t) * a * q * (1 + .06 * np.sin(t * 2 + .4)), z0 + np.sin(t) * b * q * (1 + .05 * np.cos(t * 3))])
    c = Clay((398, y0 - 280, -14), (600, y0 + 280, 560), 7.8)

    def lips(p):
        dy, dz = p[..., 1] - y0, p[..., 2] - z0
        t = np.arctan2(dz / b, dy / a)
        q = np.hypot(dy / (a * (1 + .06 * np.sin(t * 2 + .4))), dz / (b * (1 + .05 * np.cos(t * 3))))
        away = (q - 1.16) * (a + b) / 2
        fat = 44 + 9 * np.sin(t * 5 + 1) + 6 * np.sin(t * 11)
        return np.hypot(away / 1.05, (p[..., 0] - 506 - 10 * np.sin(t * 3)) / 1.5) - fat
    c.add(lips, c.low, c.low + c.dims * c.voxel, 0)
    for k in range(13):
        # Folds that hold the lips to the stone.
        t = 2 * np.pi * (k + rng.uniform(-.2, .2)) / 13
        p0, p1 = bow(t, 1.25), bow(t + rng.uniform(-.1, .1), 1.62)
        q0, q1 = np.array([486, *p0]), np.array([556, *p1])
        c.add(lambda p, q0=q0, q1=q1: capsule(p, q0, q1, 30, 13), np.minimum(q0, q1) - 34, np.maximum(q0, q1) + 34, 0, melt=22)
    c.erode(3.6, .03, 2, 4)
    model.clay(c, {0: GUM}, keep=lambda p: p[:, 2] > -6)
    # The throat, in three rings.
    t, d = np.meshgrid(np.linspace(0, 2 * np.pi, 73), np.linspace(0, 1, 90))
    x = 500 + d * 640
    beat = np.abs(np.sin(d * np.pi * 3.0)) ** .62
    r = (1.10 - .62 * d) + (.26 * beat - .13)
    wrinkle = .022 * np.sin(t * 13 + 5 * d) * beat + .03 * np.sin(t * 4 + 3)
    drop = z0 - 74 * d
    y = y0 + 26 * d + np.cos(t) * a * (r + wrinkle)
    z = drop + np.sin(t) * b * (r + wrinkle)
    ridge = 1 - beat
    dye = scale(((0, 0x07030e), (.45, 0x2a1244), (1, 0x8a5cc8)), np.clip(.10 + .50 * ridge ** 2 + .30 * d ** 1.5, 0, 1).ravel()).reshape(*t.shape, 3)
    grid = np.stack([x, y, z], -1)[:, ::-1]
    props.sheet(model, grid, dye=dye[:, ::-1], glow=(.01 + .07 * ridge ** 2.5 * d + .16 * d ** 3)[:, ::-1].ravel(), wear=0, thick=2., finish=Finish('Skin'))
    q, s = np.meshgrid(np.linspace(0, 1, 14), np.linspace(0, 2 * np.pi, 49))
    dye = scale(((0, 0xf6e6ff), (.22, 0xc99cff), (.50, 0x6f3fc0), (1, 0x180a30)), q.ravel()).reshape(*q.shape, 3)
    props.sheet(model, np.stack([np.full_like(q, 1132.), y0 + 26 + np.cos(s) * a * .78 * q, z0 - 74 + np.sin(s) * b * .78 * q], -1), dye=dye, glow=(1.6 * (1 - q) ** 1.4 + .04).ravel(), wear=0, rough=1)

    def tooth(t, r, long, x, inward=1., out=.18):
        foot = bow(t, 1.10)
        way = np.array([-out, *(-(foot - (y0, z0)) / np.linalg.norm(foot - (y0, z0)) * inward)]) + (0, *rng.normal(0, .13, 2))
        shard(model, (x, *foot), way, r, long, TOOTH, rng, sides=int(rng.integers(5, 7)), tip=0xcdb6ea, base=.42, shine=(0, .05), belly=.24, pale=.55)
    for low, high_, n, size in ((200, 340, 8, 1.), (22, 158, 8, 1.15)):
        for k, deg in enumerate(np.linspace(low, high_, n)):
            big = size * (1.75, .85, 1.35, 2.1, 1.0, 1.6, .8, 1.45)[(k + int(low)) % 8]
            tooth(np.radians(deg + rng.uniform(-4, 4)), 22 * big ** .7, 78 * big, 462 + rng.uniform(-8, 8))
    for deg in np.linspace(12, 372, 19):
        tooth(np.radians(deg + rng.uniform(-5, 5)), rng.uniform(9, 14), rng.uniform(32, 58), 528, out=-.1)


def black_mouth(hall, rng, lamps):
    """Layer 12, the Black Mouth. The walls no longer pulse. They lean towards it."""
    roof(hall, rng, lambda y: np.interp(y, [-1200, -700, -640, -160, -60, 100, 180, 620, 700, 1200], [420, 440, 560, 610, 560, 540, 520, 520, 460, 400]), rows=2)
    pipes(hall, rng, -1240, -690, 500, lambda y, row: 180 + 95 * row + 50 * np.sin(y * .013))
    # Bare ribs, and nothing between them.
    for k, y in enumerate((-652, -520, -396, -280, -172)):
        rib(hall, rng, [(566, y + 14, -12), (574, y - 50, 180), (548, y - 48, 370), (470, y + 6, 530), (360, y + 84, 672)], (44, 34, 30, 25, 18), RIBS, count=9, flat=1.7, spur=.45)
        pipes(hall, rng, y - 26, y + 30, 566, lambda yy, row: 26 + 18 * row, rows=2, r=28)
    # Stone that leans to the mouth.
    for row, (q, n, r) in enumerate(((1.62, 19, 34), (1.98, 21, 42), (2.36, 21, 48))):
        for k in range(n):
            t = 2 * np.pi * (k + .5 * (row % 2)) / n + rng.normal(0, .03)
            foot = np.array([MAW[0] + np.cos(t) * MAW[2] * q * 1.06, MAW[1] + np.sin(t) * MAW[3] * q])
            if foot[1] < -30 or foot[1] > 640 or foot[0] < 100 and foot[1] < 520:
                continue
            way = np.array([MAW[0], MAW[1]]) - foot
            way /= np.linalg.norm(way)
            long = rng.uniform(110, 170)
            a = np.radians(np.arange(0, 360, 60) + rng.uniform(-6, 6))
            u, v = np.array([1., 0, 0]), np.array([0, -way[1], way[0]])
            start = np.array([640 - 24 * row, *(foot - way * 60)])
            ends = [start + (u * np.cos(a)[:, None] + v * np.sin(a)[:, None]) * r * 1.1, start + np.array([-90 + 14 * row, *(way * long)]) + (u * np.cos(a)[:, None] + v * np.sin(a)[:, None]) * r + rng.normal(0, 4, (6, 3))]
            mason.hull(hall, np.vstack(ends), BASALT, rng, bevel=5, inset=0, grain=26, chips=0, hide=((1, 0, 0),), low=0, high=640, light=rng.uniform(.86, 1.02))
    pipes(hall, rng, 800, 1240, 490, lambda y, row: 200 + 100 * row + 50 * np.sin(y * .015))
    for a, b in ((60, 190), (600, 900)):
        mason.block(hall, (700, (a + b) / 2, 320), (4, (b - a) / 2, 340), SOIL, rng, chips=0, bevel=0, inset=0)
    ring(hall, rng, BASALT, 604, MAW[0], MAW[1], 236, 180, 40, 12, high=1.1, chips=0, inset=0, grain=0, light=.6)
    maw(hall, rng)
    violet = 0xa877e8
    lamps[0] = rig.key('hollows', .55, at=(700, -330, 560), aim=(-60, -40, 40), cone=(28, 58), color=0xb7b2ff)
    lamps += [Lamp((1010, MAW[0] + 20, MAW[1] - 50), violet, 7 * rig.BALL, 30, role='C'), Lamp((480, MAW[0], MAW[1]), violet, 26 * rig.PANE, 0, 'AREA', aim=(-1, -.1, -.25), shape=(320, 280), shadow=True, role='C'),
              Lamp((176, 56, 84), violet, 3.2 * rig.BALL, 14, role='C'), rig.window('hollows', -410, 340, 480, 420, share=.8, shadow=False), Lamp((330, 640, 400), 0xb49cff, 6 * rig.BALL, 26, role='A')]


def far_ribs(rng, layer):
    """The animal was long. Its ribs go on until the light ends."""
    made = Model(f'DeepFar{layer:02d}')
    lake(made, rng, 640, 2560, -2300, 500, wave=.6)
    for k, x in enumerate((880, 1160, 1480, 1840, 2240)):
        c, _ = beyond(-400, 300, x)
        nave(made, rng, x, 330 + 20 * k, y=c, high=beyond(0, 470, x)[1] + 20 * k, r=(40 + 4 * k, 32 + 3 * k, 16), pale=(.01, .03, .06, .10, .16)[k], lean=90)
    shore(made, rng, 340, .12)
    heaven(made, (-400, 390), (0x0f0e26, 0x3d3596, 0x9b8cf0), wide=430, tall=420, glow=1.0, core=(.4, .5))
    return made


def build(layer):
    rng = np.random.default_rng(800 + layer)
    hall = Model(f'DeepHall{layer:02d}')
    ground(hall, rng)
    shell.well(hall, rng, RIM, BASALT)
    fringe(hall, rng)
    lamps = [rig.key('hollows'), rig.card('hollows', 1.)] + [rig.lantern('hollows', (66, y, 205)) for y in (-172, 172)]
    carve, distance = {8: (crossing, far_geode), 9: (sorted_supplies, far_light), 10: (lost_camp, far_tunnels), 11: (blackwater, far_water), 12: (black_mouth, far_ribs)}[layer]
    carve(hall, rng, lamps)
    away = distance(rng, layer)
    settle(hall)
    settle(away)
    return dict(hall=hall, far=away, lamps=lamps)

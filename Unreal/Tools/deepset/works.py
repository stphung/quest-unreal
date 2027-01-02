"""What the company brings down and puts up: the hoist, its lamps, and four buildings.

A building is one model. `order` tells when each of its parts drops into place,
from 0 to .94, so that the work in the hall grows with the work in Quest.
"""
from dataclasses import dataclass

import numpy as np

from fabrics import Fabric, Finish

from . import mason
from .kit import Model, linear, mix
from .mason import Stuff, Textile

UP = np.array([0, 0, 1.])


@dataclass(frozen=True)
class Yard:
    """What a region gives to build with."""
    wood: Stuff
    beam: Stuff
    stone: Stuff
    roof: Stuff
    cloth: tuple
    lamp: int
    iron: Stuff
    brass: Stuff


def _yard(wood, beam, stone, roof, cloth, lamp, iron=0x3c3f4b, brass=0xa9773a, slate=0.):
    return Yard(Stuff(wood, vary=(5, .05, .07), line=.34, top=.22), Stuff(beam, vary=(4, .04, .05), line=.40), Stuff(stone, vary=(6, .035, .06), line=.30),
                Stuff(roof, vary=(7, .06, .08), line=.42, top=.20, rough=.8 - .25 * slate, metal=.35 * slate), cloth, lamp,
                Stuff(iron, rough=.55, metal=.5, line=.6, vary=(4, .02, .03)), Stuff(brass, rough=.42, metal=.55, vary=(2, .02, .03), line=.5, mottle=.03))


_PALETTES = dict(
    shallows=_yard(0xa06f47, 0x74503a, 0x827a70, 0xa04638, (0x341318, 0x8a2f2a, 0xc86048), 0xffc06a),
    warrens=_yard(0xa67a48, 0x765234, 0x84674c, 0x6c8a42, (0x23341a, 0x587a34, 0x9dbb5e), 0xffd07a),
    hollows=_yard(0x8b6a66, 0x5e4a62, 0x6a6a92, 0x6a4eb0, (0x231a4a, 0x5a45a8, 0x9a84e6), 0xffc890),
    reach=_yard(0x718f80, 0x4e6c64, 0x5d8079, 0x2c8a84, (0x0e3338, 0x23767a, 0x62c2b4), 0xffd8a0, 0x3a5358, 0x8f8a52),
    abyss=_yard(0x6a6684, 0x4a4866, 0x5a617c, 0x39505e, (0x121a2c, 0x32506a, 0x7ba2bc), 0xffd9a8, 0x33384c, 0x9c8a6a, 1.),
    void=_yard(0xae97c2, 0x7a6096, 0x786494, 0xbc60a2, (0x3a1244, 0x9a3f94, 0xf09ad8), 0xffe8d0, 0x43385c, 0xd0a878))
YARDS = {
    name: Yard(yard.wood.finished(Finish('Wood')), yard.beam.finished(Finish('Wood')),
               yard.stone.finished(Finish('Stone')), yard.roof.finished(Finish('Rock' if name == 'abyss' else 'Wood')),
               yard.cloth, yard.lamp, yard.iron.finished(Finish('Iron')), yard.brass.finished(Finish('Bronze')))
    for name, yard in _PALETTES.items()
}
KINDS = ("Outpost", "Cache", "Watchtower", "Bridge")


def beam(model, a, b, wide, thick, stuff, rng, *, order=0., up=UP, hide=(), bevel=None, wonky=.04, chips=0, **how):
    """A timber from a to b, hewn by hand."""
    a, b = np.asarray(a, np.float64), np.asarray(b, np.float64)
    way = b - a
    stuff = stuff.along(way)
    long = np.linalg.norm(way)
    way /= long
    side = np.cross(up, way)
    if np.linalg.norm(side) < .05:
        side = np.cross((1, 0, 0), way)
    side /= np.linalg.norm(side)
    top = np.cross(way, side)
    w, t = wide / 2, thick / 2
    corners = [(a + b) / 2 + way * long / 2 * i + side * w * j * rng.uniform(1 - wonky, 1 + wonky) + top * t * k * rng.uniform(1 - wonky, 1 + wonky) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)]
    how.setdefault('grain', 34)
    mason.hew(model, corners, stuff, rng, bevel=min(wide, thick) * .16 + .4 if bevel is None else bevel, inset=0, wonky=(0, 0, 0), chips=chips, hide=hide, order=order, **how)


def tube_grain(model, line, quads, sides, stuff):
    """Keep the original rings. At a bend each strip owns its face corners."""
    roles = np.array([stuff.along(span).selector for span in np.diff(line, axis=0)])
    # Each ring carries the outgoing direction. Only strips ending at a
    # change of axis need their incoming direction restored on export.
    for k in np.flatnonzero(np.diff(roles)):
        profile = (np.full(4, stuff.rough, np.float32), stuff.metal, roles[k], stuff.spec)
        for face in quads[k * sides:(k + 1) * sides]:
            model.seams[tuple(face + model.count)] = profile
    return np.repeat(np.append(roles, roles[-1]), sides)


def tube(model, points, radius, stuff, rng, *, sides=6, order=0., tone=None, glow=None):
    """A rope or a rod through some points."""
    p = np.asarray(points, np.float64)
    r = np.broadcast_to(np.asarray(radius, np.float64), (len(p),))
    way = np.gradient(p, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.cross(way, (.31, .22, .92))
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    top = np.cross(way, side)
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    n = side[:, None] * np.cos(a)[None, :, None] + top[:, None] * np.sin(a)[None, :, None]
    at = p[:, None] + n * r[:, None, None]
    i = np.arange(len(p) * sides).reshape(len(p), sides)
    j = np.roll(i, -1, 1)
    quads = np.stack([i[:-1], j[:-1], j[1:], i[1:]], -1).reshape(-1, 4)
    flat, normal = at.reshape(-1, 3).astype(np.float32), n.reshape(-1, 3).astype(np.float32)
    q = flat[quads[:, :3]]
    if (np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]) * normal[quads[:, 0]]).sum() < 0:
        quads = quads[:, ::-1]
    tone = stuff.draw(rng) if tone is None else tone
    dye = stuff.paint(tone, flat, normal, np.full(len(flat), .6), np.zeros(len(flat)), np.zeros(len(flat), np.float32), 3)
    selector = tube_grain(model, p, quads, sides, stuff)
    model.join(np.zeros((0, 3), int), quads, point=flat, normal=normal, dye=dye, rough=stuff.rough, metal=stuff.metal, glow=stuff.glow if glow is None else glow, spec=stuff.spec, selector=selector, wear=stuff.wear, order=order)


def chain(model, a, b, stuff, rng, *, link=19., thick=2.3, order=0., slack=0.):
    a, b = np.asarray(a, np.float64), np.asarray(b, np.float64)
    count = max(2, int(np.linalg.norm(b - a) / (link * .74)))
    at = [a + (b - a) * t - UP * slack * 4 * t * (1 - t) for t in np.linspace(0, 1, count + 1)]
    for i in range(count):
        mid, way = (at[i] + at[i + 1]) / 2, at[i + 1] - at[i]
        way /= np.linalg.norm(way)
        side = np.cross(way, (1, .13, .1))
        side /= np.linalg.norm(side)
        if i % 2:
            side = np.cross(way, side)
        t = np.linspace(0, 2 * np.pi, 13)
        ring = [mid + way * (np.cos(x) * link * .30 + np.sign(np.cos(x)) * link * .20 * (abs(np.cos(x)) > .05)) + side * np.sin(x) * link * .30 for x in t]
        tube(model, ring, thick, stuff, rng, sides=5, order=order)


def pane(model, middle, half, color, *, glow=1.6, order=0., bars=None):
    """A lit window. The light is stronger in its middle, as behind old glass."""
    x, y, z = middle
    u, v = np.meshgrid(np.linspace(-1, 1, 7), np.linspace(-1, 1, 9))
    at = np.stack([np.full_like(u, x), y + u * half[0], z + v * half[1]], -1).reshape(-1, 3)
    i = np.arange(at.shape[0]).reshape(u.shape)
    quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 4)
    near = np.clip(1.1 - .55 * np.hypot(u, v + .25), .3, 1).reshape(-1)
    dye = mix(np.broadcast_to(linear(0xe0701e), at.shape), np.broadcast_to(linear(color), at.shape), near)
    model.join(np.zeros((0, 3), int), quads, point=at, normal=(-1, 0, 0), dye=dye, rough=1., glow=glow * near, wear=0., order=order)


def lantern(model, at, yard, rng, *, size=1., order=0., hook=True):
    """The company's lamp: a cage with a roof, and a fat little flame."""
    x, y, z = at
    s = size
    if hook:
        tube(model, [(x, y, z + 17 * s), (x, y, z + 27 * s)], 1.3 * s, yard.iron, rng, sides=5, order=order)
    mason.lathe(model, (x, y, z), [(12 * s, 11 * s, 0), (13 * s, 12.5 * s, 1), (7 * s, 18 * s, .3), (2.4 * s, 21 * s, 1), (0, 22 * s, 0)], yard.iron, rng, sides=8, order=order)
    mason.lathe(model, (x, y, z), [(0, -14 * s, 0), (10 * s, -14 * s, 1), (11 * s, -11.5 * s, .3), (8 * s, -10 * s, 0)], yard.brass, rng, sides=8, order=order)
    hot = Stuff(yard.lamp, glow=2.4, rough=1, wear=0, line=0, top=0, mottle=0, vary=(0, 0, 0), warm=0)
    mason.lathe(model, (x, y, z), [(5.5 * s, -10 * s, 0), (8 * s, -4 * s, 0), (7.4 * s, 4 * s, 0), (4 * s, 10 * s, 0)], hot, rng, sides=10, order=order)
    for k in range(4):
        a = np.pi / 4 + k * np.pi / 2
        c, d = np.cos(a), np.sin(a)
        tube(model, [(x + c * 9.5 * s, y + d * 9.5 * s, z - 11 * s), (x + c * 11 * s, y + d * 11 * s, z + 11 * s)], 1.2 * s, yard.iron, rng, sides=4, order=order)


def shingles(model, rng, a, b, c, d, stuff, *, rows=6, wide=25., thick=5., sag=0., order=(0., 0.), up=None):
    """Rows of tiles on a slope. a and b are the ends of its lower edge, c and d of its upper one."""
    a, b, c, d = (np.asarray(q, np.float64) for q in (a, b, c, d))
    stuff = stuff.along(c + d - a - b)
    n = np.cross(b - a, c - a)
    n /= np.linalg.norm(n)
    if n[2] < 0:
        n = -n
    for r in range(rows):
        t0, t1 = r / rows, (r + 1.32) / rows
        l0, r0 = a + (c - a) * t0, b + (d - b) * t0
        l1, r1 = a + (c - a) * min(t1, 1.02), b + (d - b) * min(t1, 1.02)
        count = max(2, int(round(np.linalg.norm(r0 - l0) / wide)))
        edges = np.linspace(0, 1, count + 1)
        edges[1:-1] += rng.uniform(-.2, .2, count - 1) / count + (.25 / count if r % 2 else 0)
        for i in range(count):
            e0, e1 = edges[i] + .012, edges[i + 1] - .004
            lift = n * (thick * .9 + rng.uniform(0, 2.6))
            low = rng.uniform(-3, 5)
            sink = lambda e, t: -UP * sag * 4 * e * (1 - e) * (.4 + .6 * t)
            down = (l0 - l1) / np.linalg.norm(l0 - l1) * low
            corners = []
            for h in (0, 1):
                for e in (e0, e1):
                    for t, l, rr, hh in ((0, l0, r0, 1.), (1, l1, r1, .12)):
                        p = l + (rr - l) * e + sink(e, (t0, min(t1, 1))[t])
                        corners.append(p + n * h * thick + (lift if t == 0 else 0) + (down if t == 0 else 0))
            corners = [corners[k] for k in (0, 4, 2, 6, 1, 5, 3, 7)]
            mason.hew(model, corners, stuff, rng, bevel=1.7, inset=0, grain=0, wonky=(0, 0, 0), chips=int(rng.random() < .14), hide=((1, 0, 0),), order=order[0] + (order[1] - order[0]) * (r + i / count) / rows)


# ── The hoist ──────────────────────────────────────────────────────────────

def deck(name):
    """A round platform on three chains. Its rail is open to the viewer."""
    rng = np.random.default_rng(7)
    made = Model(name)
    yard = YARDS['shallows']
    for k in range(10):
        y = (k - 4.5) * 23.6
        half = np.sqrt(max(118. ** 2 - (abs(y) + 4) ** 2, 900))
        mason.block(made, (rng.uniform(-1.5, 1.5), y, 5 + rng.uniform(-.6, .9)), (half, 11, 5.2), yard.wood, rng, spin=(rng.normal(0, .3), 0, rng.normal(0, .5)), bevel=2, inset=0, grain=30, chips=int(rng.random() < .3), wonky=(0, 0, 0),
                    hide=((0, 0, -1),))
    # Two heavy bearers under it, and a hoop of iron that holds everything.
    for y in (-52, 52):
        beam(made, (-112, y, -9), (112, y, -9), 20, 18, yard.beam, rng)
    beam(made, (-62, -106, -10), (-62, 106, -10), 18, 16, yard.beam, rng)
    a = np.linspace(0, 2 * np.pi, 41)
    for r, z0, z1 in ((121, -4, 12),):
        for k in range(20):
            b = [2 * np.pi * (k + e) / 20 for e in (.0, 1.)]
            corners = [(np.cos(t) * q, np.sin(t) * q, z) for q in (r - 4, r + 3) for t in b for z in (z0, z1)]
            mason.hew(made, corners, yard.iron, rng, bevel=1.4, inset=0, grain=0, wonky=(0, 0, 0), chips=0, hide=())
    for k in range(20):
        t = 2 * np.pi * (k + .5) / 20
        mason.rock(made, (np.cos(t) * 125, np.sin(t) * 125, 4), 3.4, yard.brass, rng, cuts=6, bevel=.6, hide=(), spin=0)
    # The rail stands behind the crew.
    posts = [np.radians(q) for q in (-88, -52, -17, 17, 52, 88)]
    for t in posts:
        c, s = np.cos(t), np.sin(t)
        mason.lathe(made, (c * 113, s * 113, 8), [(5.5, 0, 1), (4.4, 6, .3), (3.2, 12, 0), (3.6, 40, 1), (3.0, 44, 0), (3.0, 72, 0), (5, 76, 1), (6.4, 82, .3), (4.6, 88, 1), (0, 91, 0)], yard.iron, rng, sides=8)
    for h, r, stuff in ((82, 3.6, yard.wood), (46, 2., yard.iron)):
        t = np.linspace(posts[0], posts[-1], 25)
        tube(made, np.stack([np.cos(t) * 113, np.sin(t) * 113, np.full(25, h + 1.)], 1), r, stuff, rng, sides=7)
    # Three chains to one ring. None of them hangs in front of a face.
    for t in (np.radians(101), np.radians(-101), 0.):
        c, s = np.cos(t) * 116, np.sin(t) * 116
        mason.block(made, (c, s, 13), (6, 6, 8), yard.iron, rng, bevel=1.8, inset=0, grain=0, chips=0, hide=())
        chain(made, (c, s, 20), (c * .05, s * .05, 300), yard.iron, rng)
    t = np.linspace(0, 2 * np.pi, 21)
    tube(made, np.stack([0 * t, np.cos(t) * 13, 306 + np.sin(t) * 13], 1), 4.2, yard.brass, rng, sides=7)
    mason.block(made, (0, 0, 334), (13, 17, 17), yard.beam, rng, bevel=4, inset=0, grain=0, chips=1, hide=())
    mason.lathe(made, (-14, 0, 334), [(0, -3, 0), (9, -3, 1), (9, 3, 1), (0, 3, 0)], yard.brass, rng, sides=12)
    # A lamp under the front beam shows the way down.
    lantern(made, (-104, 0, -44), yard, rng, size=1.15)
    return made


def posts(name):
    """Two lamps beside the shaft, on every floor that the company holds."""
    rng = np.random.default_rng(11)
    made = Model(name)
    yard = YARDS['shallows']
    for side in (-1, 1):
        x, y = 96, side * 186
        mason.block(made, (x, y, 7), (17, 17, 9), yard.stone, rng, bevel=4, inset=3, chips=1, wonky=(.04, .05, .02))
        beam(made, (x, y, 12), (x - 4, y - side * 4, 214), 13, 13, yard.beam, rng)
        beam(made, (x - 4, y, 206), (x - 42, y - side * 16, 238), 9, 9, yard.beam, rng)
        beam(made, (x - 2, y, 158), (x - 26, y - side * 9, 222), 7, 7, yard.wood, rng)
        for z in (60, 150):
            mason.lathe(made, (x - 1, y, z), [(9.6, -5, 0), (10.6, -4, 1), (10.6, 4, 1), (9.6, 5, 0)], yard.iron, rng, sides=8)
        lantern(made, (x - 40, y - side * 15, 204), yard, rng, size=1.35)
    return made


# Between two halls that lie far apart the hoist runs down a chimney in the rock. The game
# hangs its lights where the lanterns are, so both lists belong together.
CHIMNEY = ((40, -318, 236), (40, 322, 616))


def chimney(name):
    """One storey of the chimney. It meets itself above and below."""
    rng = np.random.default_rng(19)
    made = Model(name)
    # The same chimney is used in the discovery film. Retain its original shading.
    yard = _PALETTES['shallows']
    cliff = Stuff(0x4a4752, 0x5c5660, vary=(7, .04, .06), line=.30, top=.30)
    trim = Stuff(0x857868, 0x6f7078, vary=(5, .04, .06), line=.34, top=.25)
    dark = Stuff(0x0d0b12, line=0, mottle=0, vary=(0, 0, 0))
    plain = dict(chips=0, bevel=0, inset=0, grain=0, wonky=(0, 0, 0))
    # Nothing shines through the joints.
    mason.block(made, (640, 0, 380), (8, 700, 380), dark, rng, **plain)
    for side in (-1, 1):
        mason.block(made, (260, side * 560, 380), (380, 8, 380), dark, rng, **plain)
        mason.block(made, (-70, side * 960, 380), (8, 420, 380), dark, rng, **plain)
    # The back is a cliff in long steps, and so are the cheeks. The cheeks end at the cut.
    z = 0.
    for tall in (128, 118, 134, 122, 130, 128):
        middle = z + tall / 2
        y = -560 + rng.uniform(-70, 0)
        while y < 560:
            wide = rng.uniform(120, 230)
            mason.rock(made, (590 + rng.uniform(-22, 26), y + wide / 2, middle), (66, wide * .60, tall * .64), cliff, rng, cuts=9, lean=(-.7, 0, .25), spin=rng.uniform(-8, 8), hide=((1, 0, 0),), light=rng.uniform(.62, .84))
            y += wide
        for side in (-1, 1):
            x = -70.
            while x < 560:
                deep = rng.uniform(110, 190)
                mason.rock(made, (x + deep / 2, side * (452 + rng.uniform(-24, 30) - .05 * x), middle + rng.uniform(-9, 9)), (deep * .60, 74, tall * .64), cliff, rng, cuts=9, lean=(-.2, -side * .7, .25),
                           spin=rng.uniform(-8, 8), hide=((0, side, 0),), light=rng.uniform(.74, .98))
                x += deep
            y = 420.
            while y < 1240:
                wide = rng.uniform(120, 240)
                mason.rock(made, (-112 + rng.uniform(-16, 20), side * (y + wide / 2), middle + rng.uniform(-9, 9)), (48, wide * .60, tall * .64), cliff, rng, cuts=9, lean=(-.55, 0, .25), spin=rng.uniform(-8, 8),
                           hide=((1, 0, 0),), light=rng.uniform(.42, .56))
                y += wide
        z += tall
    # A collar of hewn stone once a storey: whoever passes can count them.
    for high, half, deep in ((14, 15, 30), (-12, 10, 22)):
        for k in range(15):
            a, b = [np.pi * (.5 - (j / 15) * 1.) for j in (k, k + 1)]
            corners = [(150 + np.cos(t) * q * 1.04, np.sin(t) * q, high + s * half) for q in (392 - deep, 392 + deep + 26) for t in (a - .008, b + .008) for s in (-1, 1)]
            mason.hew(made, corners, trim, rng, hide=((1, 0, 0),), chips=int(rng.random() < .5), wonky=(.01, .02, .04), grain=24, low=high - 30, high=high + 14)
    # Lanterns by turns on the left and on the right, each on a bracket.
    for x, y, z in CHIMNEY:
        side = np.sign(y)
        beam(made, (x + 6, y + side * 96, z + 52), (x, y - side * 14, z + 52), 13, 13, yard.beam, rng)
        beam(made, (x + 6, y + side * 84, z - 16), (x + 2, y + side * 22, z + 46), 9, 9, yard.wood, rng)
        chain(made, (x, y, z + 46), (x, y, z + 38), yard.iron, rng, link=12, thick=1.6)
        lantern(made, (x, y, z), yard, rng, size=1.6)
    # Somebody drove spikes and left a line behind.
    for y, low, high in ((-262, 60, 420), (286, 180, 560)):
        for z in np.linspace(low, high, 4):
            beam(made, (548, y, z), (500, y + 4, z + 5), 6, 6, yard.iron, rng)
        tube(made, [(502, y + 2, high + 4), (498, y + 9, (low + high) / 2 + 40), (506, y - 4, (low + high) / 2 - 30), (502, y + 2, low)], 3.2, yard.wood, rng)
    return made


# ── Buildings ──────────────────────────────────────────────────────────────

def outpost(made, yard, rng):
    """A crooked little house with a light in it."""
    w, d = 98, 66  # Half of its width and depth.
    n = 0
    def turn(a, b):
        return rng.uniform(a, b)
    for x, y0, y1, count in ((-d, -w, w, 5), (d, -w, w, 4)):
        for k in range(count):
            y = y0 + (y1 - y0) * (k + .5) / count
            if x < 0 and k == 2:
                continue
            mason.block(made, (x, y, 14), (17, (y1 - y0) / count / 2 - 1.5, 16), yard.stone, rng, spin=(turn(-3, 3), 0, turn(-2, 2)), bevel=5, inset=4, chips=1, order=.02 + .015 * k + (.0 if x < 0 else .02), hide=((1, 0, 0),))
    for y in (-w, w):
        for x in (-22, 24):
            mason.block(made, (x, y, 14), (23, 16, 16), yard.stone, rng, spin=(turn(-3, 3), 0, 0), bevel=5, inset=4, chips=1, order=.08, hide=((1, 0, 0),))
    # Posts, sills and plates. Everything leans a little outwards.
    for k, (x, y) in enumerate(((-d, -w), (-d, w), (d, -w), (d, w))):
        beam(made, (x, y * .97, 26), (x * 1.05, y * 1.05, 172), 19, 19, yard.beam, rng, order=.13 + .02 * k)
    for y in (-w, w):
        beam(made, (-d, y * 1.04, 168), (d, y * 1.04, 168), 17, 15, yard.beam, rng, order=.25)
    beam(made, (-d * 1.05, -w * 1.15, 166), (-d * 1.05, w * 1.15, 166), 18, 17, yard.beam, rng, order=.27)
    for side in (-1, 1):
        beam(made, (-d - 3, side * 38, 24), (-d - 4, side * 39, 162), 13, 14, yard.beam, rng, order=.29)
        # Boards between the posts, and a window in them.
        for k in range(3):
            y = side * (50 + k * 16.5)
            top, low = 160, 30
            for a, b in ((low, 82), (136, top)):
                beam(made, (-d + 3, y, a), (-d + 3, y + turn(-1, 1), b), 15.4, 7, yard.wood, rng, up=(1, 0, 0), order=.33 + .012 * k + (.02 if side > 0 else 0))
        pane(made, (-d + 2, side * 67, 109), (22, 26), yard.lamp, order=.62)
        for y, z, a, b in ((67, 83, 27, 3.4), (67, 135, 27, 3.4)):
            beam(made, (-d - 4, side * (y - a), z), (-d - 4, side * (y + a), z), 9, 7, yard.beam, rng, up=(1, 0, 0), order=.60)
        beam(made, (-d - 3, side * 67, 84), (-d - 3, side * 67, 134), 4, 4, yard.beam, rng, order=.63)
        beam(made, (-d - 3, side * 44, 110), (-d - 3, side * 90, 110), 4, 4, yard.beam, rng, order=.63)
        # Side walls. One narrow strip of them shows.
        for k in range(5):
            x = -d + 14 + k * 26
            beam(made, (x, side * (w - 1), 30), (x, side * (w + 3), 162), 25, 7, yard.wood, rng, up=(0, 1, 0), order=.37 + .008 * k)
    # The door, with a step and iron bands.
    mason.block(made, (-d - 14, 0, 9), (20, 36, 9), yard.stone, rng, bevel=4, inset=3, chips=1, order=.40)
    for k in range(4):
        beam(made, (-d + 1, -24 + k * 16, 20), (-d + 1, -24 + k * 16, 140 + (6 if k in (1, 2) else 0)), 15, 7, yard.wood, rng, up=(1, 0, 0), order=.42 + .01 * k)
    for z in (48, 112):
        beam(made, (-d - 4, -31, z), (-d - 4, 27, z), 8, 3, yard.iron, rng, up=(1, 0, 0), order=.47)
    t = np.linspace(0, 2 * np.pi, 13)
    tube(made, np.stack([np.full(13, -d - 8.), 20 + 5 * np.cos(t), 82 + 5 * np.sin(t)], 1), 1.5, yard.brass, rng, sides=5, order=.48)
    beam(made, (-d - 4, -40, 150), (-d - 4, 40, 150), 15, 14, yard.beam, rng, order=.44)
    # The roof: a wide slope for the viewer, a sagging ridge, and a small gable over the door.
    e, r = 24, 284
    for side in (-1, 1):
        beam(made, (-d - 40, side * (w + 20), 142), (4, side * (w + 14), r + 6), 15, 13, yard.beam, rng, order=.50)
        beam(made, (d + 30, side * (w + 20), 150), (-2, side * (w + 14), r + 4), 13, 11, yard.beam, rng, order=.51)
    beam(made, (0, -w - 32, r + 8), (0, w + 32, r + 8), 14, 15, yard.beam, rng, order=.53)
    shingles(made, rng, (-d - 38, -w - e, 148), (-d - 38, w + e, 148), (0, -w - e + 4, r), (0, w + e - 4, r), yard.roof, rows=6, wide=26, sag=7, order=(.64, .82))
    for side in (-1, 1):
        beam(made, (-d - 52, side * 46, 148), (-d - 46, side * 2, 206), 11, 11, yard.beam, rng, order=.84)
        shingles(made, rng, (-d - 50, side * 54, 146), (-d + 8, side * 54, 146), (-d - 50, 0, 212), (-d + 34, 0, 212), yard.roof, rows=3, wide=24, order=(.85, .88))
    for k in range(3):
        beam(made, (-d - 43, -20 + k * 20, 150), (-d - 43, -20 + k * 20, 190 if k == 1 else 172), 18, 5, yard.wood, rng, up=(1, 0, 0), order=.83)
    # A chimney, a flag, and a lamp by the door.
    for k in range(4):
        mason.block(made, (36, 62, 232 + k * 26), (17 - k, 18 - k, 13), yard.stone, rng, spin=(turn(-5, 5), 0, 0), bevel=4, inset=3, chips=1, order=.88 + .01 * k)
    mason.block(made, (36, 62, 334), (19, 20, 5), yard.stone, rng, bevel=3, inset=0, chips=1, order=.925)
    beam(made, (-d - 6, -w - 16, 0), (-d - 10, -w - 22, 318), 8, 8, yard.beam, rng, order=.90)
    flag(made, (-d - 10, -w - 20, 312), 74, 50, yard, order=.92)
    lantern(made, (-d - 24, 50, 122), yard, rng, size=.95, order=.94)
    beam(made, (-d - 4, 50, 150), (-d - 26, 50, 150), 6, 6, yard.iron, rng, order=.93)


def flag(made, at, long, high, yard, order=0.):
    """A swallow-tailed pennant that never hangs quite still."""
    from .kit import ramp
    from .props import panel
    u, v = np.meshgrid(np.linspace(0, 1, 22), np.linspace(0, 1, 12))
    cut = 1 - .24 * (1 - np.abs(v - .5) * 2)
    y = at[1] + u * long * cut
    x = at[0] - 3 + 7 * np.sin(u * 5.2) * u
    z = at[2] - v * high * (1 - .22 * u) - 9 * u + 3 * np.sin(u * 5.2 + .8) * u - .11 * high * u
    shade = .55 + .30 * np.cos(u * 5.2) * u - .12 * v
    dye = ramp(yard.cloth, shade.ravel()).reshape(*u.shape, 3)
    edge = (np.abs(v - .5) > .40) | (u * cut > .93 * cut - .0)
    dye = np.where(edge[..., None], linear(0xd99a48) * (.45 + .8 * shade[..., None]), dye)
    q = np.abs(u - .40) / .15 + np.abs(v - .5) / .27
    dye = np.where(((q < 1) & (q > .62))[..., None], linear(0xe8bd74) * (.5 + .8 * shade[..., None]), dye)
    panel(made, np.stack([x, y, z], -1), dye=dye, order=order, fabric=Fabric('WashedLinen', axis='y'))


def crate(made, at, size, yard, rng, *, yaw=0., order=0.):
    x, y, z = at
    s = size
    c, d = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
    def to(a, b, h):
        return (x + a * c - b * d, y + a * d + b * c, z + h)
    mason.block(made, (x, y, z + s), (s * .92, s * .92, s * .94), yard.wood, rng, spin=(yaw, 0, 0), bevel=1.5, inset=0, chips=0, order=order, grain=0, hide=((0, 0, -1),))
    for a in (-1, 1):
        beam(made, to(-s, -s, s + a * s * .84), to(-s, s, s + a * s * .84), s * .30, s * .15, yard.beam, rng, up=(1, 0, 0), order=order)
        beam(made, to(-s, a * s * .86, 0), to(-s, a * s * .86, 2 * s), s * .28, s * .17, yard.beam, rng, up=(c, d, 0), order=order)
        beam(made, to(-s, a * s * .9, 2 * s), to(s, a * s * .9, 2 * s), s * .22, s * .13, yard.beam, rng, order=order)
    beam(made, to(-s * .98, -s * .7, s * .3), to(-s * .98, s * .7, s * 1.7), s * .24, s * .1, yard.beam, rng, up=(1, 0, 0), order=order)


def barrel(made, at, size, yard, rng, order=0.):
    s = size
    rows = [(.72, 0, 1), (.80, .06, .3), (.96, .5, 0), (1., 1., 0), (.96, 1.5, 0), (.80, 1.94, .3), (.72, 2.0, 1), (.62, 1.95, .3), (0, 1.94, 0)]
    mason.lathe(made, at, [(r * s, h * s, e) for r, h, e in rows], yard.wood, rng, sides=16, flutes=8, deep=1.1, order=order)
    for h in (.42, 1.58):
        r = .985 * s
        mason.lathe(made, at, [(r - 1, (h - .11) * s, 0), (r + 1.4, (h - .10) * s, 1), (r + 1.4, (h + .10) * s, 1), (r - 1, (h + .11) * s, 0)], yard.iron, rng, sides=16, order=order)


def sack(made, at, size, rng, order=0., color=0xb89a6a):
    s = size
    rows = [(.4, 0, 0), (.92, .10, 0), (1.05, .5, 0), (.92, 1.0, 0), (.45, 1.36, .4), (.30, 1.44, 1), (.52, 1.66, .8), (.2, 1.6, 0)]
    mason.lathe(made, at, [(r * s, h * s, e) for r, h, e in rows], Textile(color, vary=(3, .03, .05), line=.2, fabric=Fabric('Canvas', 1.28, .4)), rng, sides=14, wobble=.07, turned=rng.uniform(0, 6), flutes=5, deep=1.4, order=order)


def cache(made, yard, rng):
    """Too many crates under a canvas."""
    for k in range(6):
        beam(made, (-66 + rng.uniform(-3, 3), -78 + k * 31, 6), (66, -78 + k * 31, 6), 29, 9, yard.wood, rng, order=.03 + .015 * k)
    spots = ((-58, -86, 150), (-58, 86, 156), (52, -86, 186), (52, 86, 192))
    for k, (x, y, h) in enumerate(spots):
        beam(made, (x, y, 0), (x * 1.04, y * 1.05, h), 12, 12, yard.beam, rng, order=.13 + .02 * k)
    beam(made, (-60, -96, 148), (-60, 96, 154), 10, 10, yard.beam, rng, order=.22)
    beam(made, (54, -96, 184), (54, 96, 190), 10, 10, yard.beam, rng, order=.24)
    crates = ((26, -48, 11, 24, 6), (28, 6, 11, 26, -4), (30, 58, 11, 22, 8), (28, -22, 60, 21, -9), (26, 28, 63, 19, 5), (-26, -58, 11, 18, 12))
    for k, (x, y, z, s, yaw) in enumerate(crates):
        crate(made, (x, y, z), s, yard, rng, yaw=yaw, order=.28 + .055 * k)
    barrel(made, (-30, 52, 11), 21, yard, rng, order=.63)
    barrel(made, (-34, 8, 11), 18, yard, rng, order=.67)
    sack(made, (-44, -22, 11), 17, rng, order=.71)
    sack(made, (24, -18, 102), 14, rng, order=.74, color=0xa58a72)
    # The canvas sags between its ropes.
    from .kit import ramp
    from .props import panel
    u, v = np.meshgrid(np.linspace(-1, 1, 34), np.linspace(1, 0, 22))
    x = -84 + v * 150
    z = 150 + 41 * v ** .8 - 13 * (1 - u ** 2) * np.sin(np.pi * v) ** .8 - 14 * (1 - v) ** 6 * (1 + .5 * np.cos(u * 14))
    shade = .50 + .16 * np.cos(u * np.pi * 5) * .6 + .18 * v - .22 * np.exp(-((u ** 2 - 1) / .12) ** 2)
    dye = ramp(yard.cloth, shade.ravel()).reshape(*u.shape, 3)
    stripe = np.mod((u + 1) * 3.5, 1) < .5
    dye = np.where(stripe[..., None], dye, dye * .35 + linear(0xe2cfa8) * (.25 + .65 * shade[..., None]))
    panel(made, np.stack([x, u * 104, z], -1), dye=dye, order=.82, thick=3., fabric=Fabric('Canvas', wear=.3, axis='x'))
    for y in (-100, 100):
        tube(made, [(-84, y, 146), (-104, y * 1.10, 76), (-112, y * 1.15, 4)], 1.5, Textile(0xb79a68, fabric=Fabric('Cord')), rng, sides=5, order=.86)
        mason.block(made, (-112, y * 1.15, 6), (3, 3, 10), yard.beam, rng, bevel=1, inset=0, grain=0, chips=0, order=.86)
    lantern(made, (-66, 64, 118), yard, rng, size=1.05, order=.93)


def watchtower(made, yard, rng):
    """Tall enough to see trouble before trouble sees us."""
    for k, (x, y) in enumerate(((-46, -52), (-46, 52), (46, -52), (46, 52))):
        mason.block(made, (x, y, 12), (22, 22, 15), yard.stone, rng, spin=(rng.uniform(-8, 8), 0, 0), bevel=5, inset=4, chips=1, order=.02 + .02 * k)
        beam(made, (x, y, 22), (x * .66, y * .70, 300), 15, 15, yard.beam, rng, order=.10 + .02 * k)
    def leg(z, x, y):
        t = (z - 22) / 278
        return np.array([x * 46 * (1 - .34 * t), y * 52 * (1 - .30 * t), z])
    for level, (z0, z1) in enumerate(((44, 122), (132, 204), (212, 276))):
        o = .19 + .10 * level
        for x in (-1, 1):
            beam(made, leg(z0, x, -1.12) - (7 * (x < 0), 0, 0), leg(z0, x, 1.12) - (7 * (x < 0), 0, 0), 11, 10, yard.beam, rng, order=o)
        for s in (-1, 1):
            beam(made, leg(z0 + 6, -1, -s) - (9, 0, 0), leg(z1, -1, s) - (9, 0, 0), 9, 7, yard.wood, rng, up=(1, 0, 0), order=o + .03)
            beam(made, leg(z0, -1, s), leg(z0, 1, s), 9, 9, yard.beam, rng, order=o + .05)
    # A ladder on the right, for those who look for it.
    for s in (-1, 1):
        beam(made, (-60 + 3, 26 + s * 12, 4), (-42, 22 + s * 10, 296), 5, 5, yard.wood, rng, order=.50)
    for k in range(10):
        z = 26 + k * 27
        x = -60 + 18 * z / 296
        beam(made, (x - 3, 26 - 13, z), (x - 3, 26 + 13, z), 4.6, 4, yard.wood, rng, order=.51 + .004 * k)
    # The platform, and a rail to lean on.
    for k in range(6):
        beam(made, (-62, -66 + k * 26.4, 304), (58, -66 + k * 26.4, 304), 25, 9, yard.wood, rng, order=.56 + .012 * k)
    beam(made, (-58, -82, 294), (-58, 82, 294), 12, 12, yard.beam, rng, order=.55)
    for k in range(6):
        y = -70 + k * 28
        beam(made, (-60, y, 306), (-62, y, 348), 7, 7, yard.beam, rng, order=.65 + .01 * k)
    beam(made, (-62, -84, 350), (-62, 84, 352), 11, 9, yard.wood, rng, order=.72)
    for k, (x, y) in enumerate(((-54, -68), (-54, 68), (50, -68), (50, 68))):
        beam(made, (x, y, 306), (x * .94, y * .94, 416), 10, 10, yard.beam, rng, order=.74 + .01 * k)
    # Its hat, with a point that has bent over the years.
    tip = np.array([6, 9, 516.])
    corners = [np.array([x, y, 408.]) for x, y in ((-88, -98), (-88, 98), (84, 98), (84, -98))]
    for k in range(4):
        a, b = corners[k], corners[(k + 1) % 4]
        if k == 2:
            continue
        w = (b - a) / np.linalg.norm(b - a) * 5
        shingles(made, rng, a, b, tip - w, tip + w, yard.roof, rows=6, wide=27, order=(.80, .89))
    for k in (0, 1):
        beam(made, corners[k] + (-3, 0, 4), tip + (-5, 0, 8), 9, 8, yard.beam, rng, order=.90)
    mason.lathe(made, tip - (0, 0, 4), [(7, 0, 0), (8, 5, 1), (4, 12, .3), (6, 17, 1), (3, 24, 0), (0, 40, 0)], yard.brass, rng, sides=8, order=.92)
    lantern(made, (-34, 0, 372), yard, rng, size=1.9, order=.94)
    flag(made, (-64, 78, 398), 64, 40, yard, order=.93)


def bridge(made, yard, rng):
    """Two piers, two ropes, and as many planks as we can spare."""
    for s in (-1, 1):
        for k in range(3):
            mason.block(made, (-44 + k * 46, s * (80 + rng.uniform(-2, 3)), 4), (22, 22, 12), yard.stone, rng, spin=(rng.uniform(-5, 5), 0, 0), bevel=5, inset=4, chips=1, order=.03 + .03 * k + (.09 if s > 0 else 0))
        for k, x in enumerate((-52, 50)):
            beam(made, (x, s * 82, 8), (x * 1.02, s * 88, 104), 15, 15, yard.beam, rng, order=.24 + .02 * k + (.04 if s > 0 else 0))
            mason.lathe(made, (x * 1.02, s * 88, 102), [(10, 0, 1), (11, 5, .3), (6, 12, 1), (0, 15, 0)], yard.brass, rng, sides=8, order=.30)
    def sagging(t, low=20.):
        return -low * np.sin(np.pi * t)
    for x in (-40, 38):
        t = np.linspace(0, 1, 15)
        tube(made, np.stack([np.full(15, x), -84 + 168 * t, 17 + sagging(t)], 1), 4., Textile(0xa9895a, fabric=Fabric('Cord', axis='y')), rng, sides=6, order=.33)
    for k in range(11):
        t = (k + .5) / 11
        y = -80 + 160 * t
        z = 24 + sagging(t)
        slope = -np.cos(np.pi * t) * 20 * np.pi / 160
        half = 52 + rng.uniform(-5, 6)
        mason.block(made, (rng.uniform(-3, 3), y, z), (half, 6.6, 4), yard.wood, rng, spin=(rng.uniform(-3, 3), 0, np.degrees(np.arctan(slope)) * 1.), bevel=1.5, inset=0, grain=36, chips=int(rng.random() < .35), wonky=(0, 0, 0), order=.40 + .035 * k)
    for x in (-52, 50):
        t = np.linspace(0, 1, 17)
        for high, low, r in ((92, 26, 3.2), (58, 24, 2.)):
            tube(made, np.stack([np.full(17, x * 1.02), -88 + 176 * t, high + sagging(t, low)], 1), r, Textile(0xb79a68, fabric=Fabric('Cord')), rng, sides=6, order=.82 if high > 80 else .85)
        for k in range(1, 7):
            q = k / 7
            tube(made, [(x * 1.02, -88 + 176 * q, 92 + sagging(q, 26)), (x * .95, -84 + 168 * q, 22 + sagging(q))], 1.6, Textile(0xb79a68, fabric=Fabric('Cord')), rng, sides=5, order=.88)
    for s in (-1, 1):
        beam(made, (-54, s * 88, 116), (-76, s * 88, 122), 6, 6, yard.iron, rng, order=.92)
        lantern(made, (-74, s * 88, 94), yard, rng, size=1., order=.94)


MAKERS = (outpost, cache, watchtower, bridge)


def dress(made, kind, tier, yard, rng):
    """What the region does to it: moss and caps, crystals, shells, spikes, or pieces that no longer touch the ground."""
    spots = {0: [(-86, -84, 4), (-84, 100, 0), (-60, 118, 0)], 1: [(-86, 84, 0), (-84, -70, 0), (60, 104, 0)], 2: [(-70, -60, 0), (-70, 62, 0), (40, 78, 0)], 3: [(-66, -98, 2), (74, 100, 2), (-66, 100, 2)]}[kind]
    if tier == 'warrens':
        for x, y, z in spots:
            for _ in range(3):
                h, r = rng.uniform(12, 30), rng.uniform(7, 14)
                a, b = x + rng.uniform(-14, 10), y + rng.uniform(-16, 16)
                mason.lathe(made, (a, b, z), [(r * .30, 0, 0), (r * .22, h * .6, 0), (r * .26, h, 0)], Stuff(0xd8c6a0, finish=Finish('Leaf')), rng, sides=8, order=.95)
                mason.lathe(made, (a, b, z + h * .86), [(r * .7, -2, 0), (r, 1, 1), (r * .92, r * .34, 0), (r * .5, r * .66, 0), (0, r * .74, 0)], Stuff(0xc76a3c, finish=Finish('Leaf'), vary=(9, .06, .06), top=.4), rng, sides=12, order=.95)
    elif tier == 'hollows':
        for x, y, z in spots:
            for _ in range(3):
                mason.crystal(made, (x + rng.uniform(-10, 10), y + rng.uniform(-14, 14), z - 4), (rng.uniform(-.4, .2), rng.uniform(-.5, .5), 1), rng.uniform(5, 9), rng.uniform(24, 50), Stuff(0x6f5fe0, finish=Finish('Crystal'), tip=0xb9f0ff, polished=.45, glow=.22, line=.5), rng, order=.95)
    elif tier == 'reach':
        for x, y, z in spots:
            for _ in range(5):
                r = rng.uniform(5, 11)
                mason.lathe(made, (x + rng.uniform(-16, 12), y + rng.uniform(-18, 18), z), [(r, 0, 0), (r * .8, r * .7, 1), (r * .42, r * 1.05, .4), (r * .30, r * .92, 0)], Stuff(0xd9cdb4, 0xe0a0a0, finish=Finish('Bone'), vary=(8, .05, .06)), rng, sides=9, flutes=4, deep=1, order=.95)
    elif tier == 'abyss':
        for x, y, z in spots:
            for k in range(3):
                beam(made, (x, y + k * 11 - 11, z), (x - 16, y + k * 14 - 14, z + rng.uniform(34, 56)), 6, 6, yard.iron, rng, order=.95)
    elif tier == 'void':
        for x, y, z in spots:
            for _ in range(3):
                mason.rock(made, (x + rng.uniform(-16, 10), y + rng.uniform(-26, 26), z + rng.uniform(26, 120)), rng.uniform(6, 14), yard.stone, rng, cuts=8, hide=(), order=.95)


def building(name, kind, tier):
    """One of the four kinds, as the people of a region would build it."""
    rng = np.random.default_rng(900 + 10 * kind + list(YARDS).index(tier))
    made = Model(name)
    yard = YARDS[tier]
    MAKERS[kind](made, yard, rng)
    dress(made, kind, tier, yard, rng)
    return made


def plot(name, kind):
    """Pegs and string show where it could stand."""
    made = Model(name)
    pegs(made, kind)
    return made


def pegs(made, kind):
    rng = np.random.default_rng(40 + kind)
    yard = YARDS['shallows']
    wide, deep, high = ((122, 86, 300), (104, 76, 206), (84, 74, 420), (104, 66, 130))[kind]
    rope = Textile(0xcdb27c, fabric=Fabric('Cord'))
    corners = [(-deep, -wide), (-deep, wide), (deep, wide), (deep, -wide)]
    for k, (x, y) in enumerate(corners):
        beam(made, (x, y, -2), (x + rng.uniform(-3, 3), y + rng.uniform(-3, 3), 30), 7, 7, yard.wood, rng, order=.0)
        a, b = np.array([x, y, 22.]), np.array([*corners[(k + 1) % 4], 22.])
        t = np.linspace(0, 1, 9)[:, None]
        tube(made, a + (b - a) * t - UP * 5 * np.sin(np.pi * t), 1.3, rope, rng, sides=5, order=.0)


def scaffold(name, kind):
    """It goes up before the house does: first the pegs, then the posts, and the planks at the top last."""
    rng = np.random.default_rng(60 + kind)
    made = Model(name)
    yard = YARDS['shallows']
    pegs(made, kind)
    wide, deep, high = ((128, 104, 280), (112, 98, 200), (94, 82, 400), (112, 80, 120))[kind]
    for k, (x, y) in enumerate(((-deep, wide), (deep, wide), (deep, -wide), (-deep, -wide))):
        beam(made, (x, y, 0), (x * .98, y * .99, high + rng.uniform(0, 24)), 8, 8, yard.wood, rng, order=.05 + .09 * k)
    levels = [z for z in np.arange(84, high, 96)]
    for step, z in enumerate(levels):
        when = .42 + .36 * step / len(levels)
        beam(made, (-deep, -wide - 14, z), (-deep, wide + 14, z + rng.uniform(-4, 4)), 7, 7, yard.wood, rng, order=when)
        for y in (-wide, wide):
            beam(made, (-deep - 10, y, z - 4), (deep + 10, y, z - 4), 6, 6, yard.wood, rng, order=when + .05)
            # Loose turns of rope hold every joint.
            mason.lathe(made, (-deep, y, z), [(6.5, -6, 0), (8, -4, 1), (7, 0, .3), (8, 4, 1), (6.5, 6, 0)], Textile(0xcdb27c, fabric=Fabric('Cord')), rng, sides=8, order=when + .02)
    if kind != 3:
        z = levels[-1] + 6
        side = 1 if kind == 0 else -1
        for k in range(2):
            beam(made, (-deep - 8 + k * 18, -side * 10, z), (-deep - 8 + k * 18, side * (wide + 8), z), 17, 5, yard.wood, rng, order=.86 + .04 * k)
    beam(made, (-deep, -wide, 6), (-deep, -wide + (high * .5), min(high, wide * 1.4)), 6, 6, yard.wood, rng, order=.38)
    return made

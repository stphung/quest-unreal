"""Layers 4 to 7. A street of homes under the earth, until something else moved in."""
import bmesh
import numpy as np

from fabrics import Fabric, Finish, TROUSERS

from . import mason, props, rig, root, shell, works
from .kit import Clay, Lamp, Model, Paint, linear, mix, noise, step
from .mason import Stuff, Textile
from .sdf import capsule

EARTH = Stuff(0x62544a, 0x56504e, vary=(5, .03, .04), top=.22, finish=Finish('Rock'))
FIELD = Stuff(0x776a5c, 0x5f625f, vary=(6, .03, .055), line=.26, finish=Finish('Stone'))
FLAG = Stuff(0x443f40, 0x3d4856, top=.20, vary=(8, .03, .05), finish=Finish('Stone'))
TRIM = Stuff(0x8a7860, 0x74705f, line=.30, finish=Finish('Stone'))
OAK = Stuff(0x6a4a34, 0x5a4236, vary=(5, .05, .07), line=.32, finish=Finish('Wood'))
DARKOAK = Stuff(0x4a352b, 0x40342f, vary=(5, .04, .05), line=.3, finish=Finish('Wood'))
IRON = Stuff(0x3a3c44, line=.6, vary=(4, .02, .03), finish=Finish('Iron'))
BRASS = Stuff(0xa9773a, vary=(2, .02, .03), line=.5, mottle=.03, finish=Finish('Bronze'))
CLAYPOT = Stuff(0x8c5a42, 0x7a6048, vary=(6, .05, .06), line=.3, finish=Finish('Stone'))
SOIL = Stuff(0x2b2320, vary=(2, .01, .01), finish=Finish('Soil'))
MOSS = Stuff(0x59603a, 0x6f673b, vary=(6, .05, .06), line=.34, top=.34, often=.18, finish=Finish('Grass'))
BARK = Stuff(0x5d4136, 0x4f3a34, vary=(4, .03, .04), line=.1, mottle=.10, finish=Finish('Bark'))
ROPE = Textile(0x8d7552, vary=(2, .02, .03), line=0, fabric=Fabric('Cord'))
GHOST = Stuff(0x9a8870, 0x8c7a6a, vary=(4, .03, .04), line=.16, top=.24, finish=Finish('Leaf'))
WET = Stuff(0x5d6460, 0x4f5c5e, vary=(6, .03, .04), line=.36, top=.3, finish=Finish('Stone'), polished=.34)
SLATE = Stuff(0x6d7680, 0x5c6a72, vary=(8, .03, .05), line=.32, top=.24, finish=Finish('Stone'))
FRESH = Stuff(0x7c4c33, 0x6a4334, vary=(4, .04, .05), line=.1, top=.2, finish=Finish('Rock'))
WAX = Textile(0xb29a66, 0xa58d5c, vary=(3, .03, .03), line=.30, top=.2, fabric=Fabric('Canvas', .92, 1.))
ICE = Stuff(0x2b7d95, 0x4399ad, vary=(5, .05, .07), line=.5, top=.4, warm=0, glow=.12, finish=Finish('Ice'))
WATER = Finish('Water')
RUNE = Stuff(0x7ff0da, glow=1.6, rough=.9, line=0, top=0, vary=(0, 0, 0), wear=0, mottle=0, warm=0)
STEM = Stuff(0xa49a84, vary=(3, .02, .03), line=.1, finish=Finish('Leaf'))
TEAL = Stuff(0x276b65, vary=(4, .03, .04), line=.12, top=.2, warm=.2, glow=.3, finish=Finish('Leaf'))
SPOT = Stuff(0x8fdcc6, vary=(2, .02, .02), line=.1, top=.1, warm=0, glow=.45, finish=Finish('Leaf'))
UMBER = Stuff(0x74493a, 0x6d5138, vary=(5, .04, .05), line=.14, top=.2, finish=Finish('Leaf'))
# Mushroom spots, washing pegs and crockery share one dye.
CREAM, PEG, DISH = (Stuff(0xc2b193, vary=(2, .02, .03), line=.1, top=.1, finish=Finish(name)) for name in ('Leaf', 'Wood', 'Stone'))

SUN = 0xffdba6  # What is left of the evening when it reaches our floor.

COB = Paint(0x3a3032, 0x83705f, 0xb39f82, jitter=0, edge=.30, wear=1., finish=Finish('Soil'))
TURF = Paint(0x20241c, 0x4b5434, 0x8c8a4c, jitter=0, edge=.55, wear=.6, finish=Finish('Grass'))


# ── Shapes that this street is made of ─────────────────────────────────────

def clip(outline, way, reach):
    """What is left of a convex outline on the near side of a line."""
    side = outline @ np.asarray(way) - reach
    if (side <= 0).all():
        return outline
    out = []
    for i in range(len(outline)):
        a, b, s, t = outline[i - 1], outline[i], side[i - 1], side[i]
        if (s <= 0) != (t <= 0):
            out.append(a + (b - a) * s / (s - t))
        if t <= 0:
            out.append(b)
    return np.array(out).reshape(-1, 2)


def mosaic(rng, low, high, size, *, gap=4.5, stray=.62, lost=.16, avoid=None):
    """Stones that found their places by themselves: convex outlines with straight sides that fit each other.
    `avoid` gets an outline and gives back what may stay of it, or None."""
    low, high, size = (np.asarray(v, np.float64) for v in (low, high, size))
    many = np.ceil((high - low) / size).astype(int) + 3
    seeds = [low + size * (np.array([i - 1 + .5 * (j % 2), j - 1]) + rng.uniform(-.5, .5, 2) * stray) for j in range(many[1]) for i in range(many[0])]
    seeds = np.array([s for s in seeds if rng.random() >= lost])
    out = []
    for s in seeds:
        if ((s < low - size * .4) | (s > high + size * .4)).any():
            continue
        r = 3 * size
        shape = np.array([s + r * (-1, -1), s + r * (1, -1), s + r * (1, 1), s + r * (-1, 1)])
        rest = seeds - s
        near = np.argsort((rest ** 2).sum(1))[1:22]
        for d in rest[near]:
            long = np.hypot(*d)
            shape = clip(shape, d / long, (d / long) @ s + long / 2 - gap / 2)
        for axis in (0, 1):
            way = np.eye(2)[axis]
            shape = clip(clip(shape, way, high[axis]), -way, -low[axis])
            if len(shape) < 3:
                break
        if len(shape) > 2 and avoid is not None:
            shape = avoid(shape)
        if shape is not None and len(shape) > 2 and area(shape) > 260:
            out.append(shape)
    return out


def area(shape):
    x, y = shape.T
    return abs(float(x @ np.roll(y, -1) - y @ np.roll(x, -1))) / 2


def narrow(shape):
    """The least width of an outline. Splinters of stone catch the light like scratches on a lens."""
    if len(shape) < 3:
        return 0.
    ways = np.roll(shape, -1, 0) - shape
    long = np.hypot(*ways.T)
    ways = ways[long > .5] / long[long > .5, None]
    return min(np.ptp(shape @ np.array([-w[1], w[0]])) for w in ways)


def beside(shape, middle, r, wide=1., high=1.):
    """The part of an outline that does not lie in a round opening. One straight cut is enough for a stone."""
    k = np.array([1 / wide, 1 / high])
    q = (shape - middle) * k
    away = q.mean(0)
    far = np.hypot(*away)
    if far < 1e-6 or (np.hypot(*q.T) < r).all():
        return None
    cut = clip(q, -away / far, -r)
    return cut / k + middle if len(cut) > 2 else None


def plate(model, outline, stuff, rng, *, front, deep, axis=0, tilt=(0, 0), bevel=5.5, inset=5., grain=28., light=1., order=0., low=None, high=None, chips=0, tone=None, back=False):
    """A slab with any convex outline. Axis 0 stands in a wall and looks at us, axis 2 lies in the floor."""
    outline = np.asarray(outline, np.float64)
    keep = [i for i in range(len(outline)) if np.hypot(*(outline[i] - outline[i - 1])) > 3.5]
    if len(keep) < 3:
        return
    outline = outline[keep]
    middle = outline.mean(0)
    lean = (outline - middle) @ np.asarray(tilt)
    bm = bmesh.new()
    rings = []
    for depth, grow in ((front, 1.), (front + deep if axis == 0 else front - deep, 1.02)):
        at = np.column_stack([depth + lean, middle + (outline - middle) * grow]) if axis == 0 else np.column_stack([middle + (outline - middle) * grow, depth + lean])
        rings.append([bm.verts.new(p) for p in at])
    n = len(outline)
    for i in range(n):
        bm.faces.new((rings[0][i - 1], rings[0][i], rings[1][i], rings[1][i - 1]))
    bm.faces.new(rings[0])
    bm.faces.new(rings[1][::-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    for _ in range(chips):
        i = int(rng.integers(n))
        p = np.array(rings[0][i].co if rings[0][i].is_valid else (0, 0, 0))
        out = np.insert((outline[i] - middle) / max(np.hypot(*(outline[i] - middle)), 1), 0 if axis == 0 else 2, -.9 if axis == 0 else .9)
        out /= np.linalg.norm(out)
        mason._cut(bm, p - out * rng.uniform(5, 13), out)
        break
    hide = () if back else (((1, 0, 0),) if axis == 0 else ((0, 0, -1),))
    reach = np.sqrt(area(outline))
    mason._finish(bm, model, stuff, rng, bevel=min(bevel, reach * .13), inset=inset, grain=grain, hide=hide, order=order, low=low, high=high, tone=tone, light=light)


def bend(points, steps=7):
    """A smooth line through some points."""
    points = np.asarray(points, np.float64)
    padded = np.vstack([2 * points[0] - points[1], points, 2 * points[-1] - points[-2]])
    out = []
    for a, b, c, d in zip(padded, padded[1:], padded[2:], padded[3:]):
        for t in np.linspace(0, 1, steps, endpoint=False):
            out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.array(out + [points[-1]])


def tube(model, rng, line, r, stuff, *, sides=7, order=0., tone=None, light=1., rotation=None):
    """Rope, stem or thin root along a line. `r` is one radius or one for every point."""
    line = np.asarray(line, np.float64)
    r = np.broadcast_to(np.asarray(r, np.float64), len(line)) if np.ndim(r) == 0 or len(np.atleast_1d(r)) == len(line) else np.interp(np.linspace(0, 1, len(line)), np.linspace(0, 1, len(r)), r)
    way = np.gradient(line, axis=0)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-6)
    u = np.cross(way[0], (.31, .17, .93) if abs(way[0][2]) < .9 else (1, 0, 0))
    points, normals = [], []
    for p, w, q in zip(line, way, r):
        u = u - w * (u @ w)
        u /= np.linalg.norm(u)
        v = np.cross(w, u)
        a = np.linspace(0, 2 * np.pi, sides, endpoint=False)[:, None]
        n = np.cos(a) * u + np.sin(a) * v
        points.append(p + n * q)
        normals.append(n)
    p, n = np.concatenate(points).astype(np.float32), np.concatenate(normals).astype(np.float32)
    i = np.arange(len(p)).reshape(len(line), sides)
    j = np.roll(i, -1, 1)
    quads = np.stack([i[:-1], j[:-1], j[1:], i[1:]], -1).reshape(-1, 4)
    a = p[quads]
    if (np.cross(a[:, 1] - a[:, 0], a[:, 3] - a[:, 0]) * n[quads[:, 0]]).sum() < 0:
        quads = quads[:, ::-1]
    tone = stuff.draw(rng) if tone is None else tone
    t = np.repeat(np.linspace(0, 1, len(line)), sides)
    dye = stuff.paint(tone, p, n, .3 + .4 * t, np.zeros(len(p)), np.zeros(len(p)), int(rng.integers(1 << 20))) * light
    selector = works.tube_grain(model, line if rotation is None else line @ rotation.T, quads, sides, stuff)
    model.join(np.zeros((0, 3), int), quads, point=p, normal=n, dye=dye, rough=stuff.rough, metal=stuff.metal, glow=stuff.glow, spec=stuff.spec, selector=selector, wear=stuff.wear, order=order)


def square(four):
    """Four corners in the order that a block wants: low y before high, and low z before high in each. Its chips fall off the wrong side otherwise."""
    four = np.asarray(four)
    way = four - four.mean(0)
    signs = np.array([(-1, -1), (-1, 1), (1, -1), (1, 1)])
    orders = [(0, 1, 2, 3), (1, 0, 3, 2), (2, 3, 0, 1), (3, 2, 1, 0), (0, 2, 1, 3), (2, 0, 3, 1), (1, 3, 0, 2), (3, 1, 2, 0)]
    return four[list(max(orders, key=lambda o: (way[list(o)] * signs).sum()))]


def settle(model):
    """A cut on a thin stone can throw one corner far out. Bring it home."""
    for at in model.parts['point']:
        if len(at) < 3000:
            middle = np.median(at, 0)
            far_ = np.abs(at - middle)
            reach = np.percentile(far_, 88, axis=0) * 2.6 + 14
            if (far_ > reach).any():
                at[:] = np.clip(at, middle - reach, middle + reach)


def ring(model, rng, stuff, x, y, z, r, band, deep, count, *, span=(0, 360), swell=.12, order=0., gap=3., high=1., **how):
    """Wedge stones, or curved timbers, round an opening."""
    a = np.radians(np.linspace(*span, count + 1))
    a[1:-1] += rng.normal(0, .16 * (a[1] - a[0]) * .5, count - 1)
    for a0, a1 in zip(a, a[1:]):
        out = r + band * rng.uniform(1 - swell, 1 + swell)
        f = x + rng.uniform(-3, 3)
        pad = gap / 2 / r
        four = square([(y + np.cos(b) * q, z + np.sin(b) * q * high) for b in (a0 + pad, a1 - pad) for q in (r, out)])
        corners = [(px, *c) for px in (f, f + deep) for c in four]
        middle = (a0 + a1) * .5
        tangent = (0, -np.sin(middle), high * np.cos(middle))
        mason.hew(model, corners, stuff.along(tangent), rng, wonky=(0, .015, .015), order=order, hide=how.get('hide', ((1, 0, 0),)), **{k: v for k, v in how.items() if k != 'hide'})


def wheel(model, at, profile, stuff, rng, **how):
    """A turned form that looks at us: its axis runs along X, and height counts towards the viewer."""
    mason.lathe(model, (0, 0, 0), profile, stuff.along((1, 0, 0)), rng, low=-90, high=90, **how)
    for key in ('point', 'normal'):
        part = model.parts[key][-1]
        part[:] = np.column_stack([-part[:, 2], part[:, 1], part[:, 0]]) + (np.asarray(at, np.float32) if key == 'point' else 0)


def disc(y, z, r, sides=14, high=1., turn=0.):
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False) + turn
    return np.column_stack([y + np.cos(a) * r, z + np.sin(a) * r * high])


# ── Homes ──────────────────────────────────────────────────────────────────

def loaf(y, z, wide, high, power=2.5):
    """Rough distance to the outline of a home: a loaf of bread, cut in half."""
    f = (np.abs(y / (wide / 2)) ** power + np.abs(np.maximum(z, 0) / high) ** power) ** (1 / power)
    return (f - 1) * min(wide / 2, high) * .9


def round_door(model, rng, x, y, z, r, paint, *, planks=6, ajar=0., hinge=1, iron=IRON, missing=()):
    """Planks in a circle, two iron straps and a knob in the middle, as it should be."""
    first = len(model.parts['point'])
    outline = disc(y, z, r, 22)
    edges = np.linspace(-r, r, planks + 1)
    for k, (a, b) in enumerate(zip(edges, edges[1:])):
        if k in missing:
            continue
        board = clip(clip(outline, (1, 0), y + b - 1.3), (-1, 0), -(y + a + 1.3))
        plate(model, board, paint, rng, front=x + rng.uniform(-1.6, 1.6), deep=9, bevel=3.4, inset=3.6, low=z - r * 1.5, high=z + r, tilt=(0, rng.normal(0, .004)), back=ajar > 0)
    for s in (-1, 1):
        half = np.sqrt(max(r * r - (r * .5) ** 2, 0)) - 4
        long = half * 1.72
        a = y + hinge * (half - long / 2)
        mason.block(model, (x - 6, a, z + s * r * .5), (3.6, long / 2, 7.5), iron, rng, wonky=(0, 0, .10), bevel=2.4, inset=0, chips=0, hide=((1, 0, 0),))
        for k in (-.42, 0, .42):
            mason.rock(model, (x - 11, a + k * long, z + s * r * .5), (4.5, 5.5, 5.5), iron, rng, cuts=4, bevel=1.4, spin=0)
    for q, d in ((13, -4), (8.5, -12)):
        plate(model, disc(y, z, q, 10), BRASS, rng, front=x + d, deep=9, bevel=2.6, inset=0, grain=0)
    if ajar:
        # It turns on its hinges, towards us.
        c, s = np.cos(np.radians(ajar)), np.sin(np.radians(ajar))
        axis = np.array([x + 6, y + hinge * r])
        for key in ('point', 'normal'):
            for part in model.parts[key][first:]:
                a, b = (part[:, 0] - axis[0], part[:, 1] - axis[1]) if key == 'point' else (part[:, 0].copy(), part[:, 1].copy())
                part[:, 0], part[:, 1] = c * a + hinge * s * b, -hinge * s * a + c * b
                if key == 'point':
                    part[:, 0] += axis[0]
                    part[:, 1] += axis[1]


def lit_window(model, rng, x, y, z, r, *, lit=1., frame=OAK, inside=None):
    """Somebody is at home. The lamp stands low in the room, so the pane is brightest there."""
    q, a = np.meshgrid(np.linspace(0, r, 9), np.linspace(0, 2 * np.pi, 28))
    py, pz = np.cos(a) * q, np.sin(a) * q
    near = np.clip(1 - np.hypot(py - r * .18, pz + r * .35) / (r * 1.5), 0, 1)
    dye = mix(np.broadcast_to(linear(0xa8481a), (*q.shape, 3)), np.broadcast_to(linear(0xffb650), (*q.shape, 3)), np.clip(near * 1.6, 0, 1))
    dye = mix(dye, np.broadcast_to(linear(0xffe6a4), dye.shape), np.clip(near * 2.6 - 1.5, 0, 1))
    # Drawn curtains, a little darker than the room.
    drape = step(.30, .52, np.abs(py / r) - .22 * (pz / r)) * .62
    dye = dye * (1 - drape[..., None])
    if not lit:
        dye = np.broadcast_to(linear(0x1c1a22), dye.shape)
    at = np.stack([np.full_like(q, x + 9), y + py, z + pz], -1)
    props.sheet(model, at, dye=dye, glow=1.25 * lit, wear=0, rough=.5)
    w = max(8, r * .27)
    wheel(model, (x, y, z), [(r - 3, -10, 0), (r - 2, 8, 0), (r, 11, 1), (r + w * .5, 12, .35), (r + w - 2, 10, 1), (r + w, 6, .35), (r + w, -10, 0)], frame, rng, sides=30, wobble=.012, turned=rng.uniform(0, 3))
    b = max(2.8, r * .075)
    mason.block(model, (x + 1, y, z), (4, b, r), frame, rng, bevel=1.4, inset=0, chips=0, wonky=(0, .1, 0))
    mason.block(model, (x + 1, y, z), (4, r, b), frame, rng, bevel=1.4, inset=0, chips=0, wonky=(0, 0, .1))


def home(model, rng, y, wide, high, *, x=500., foot=0., door=None, windows=(), turf=1., seed=0, stones=True, brow=46., tear=None, coarse=1.):
    """One home: hand-smoothed walls of clay that bulge a little, field stones at its feet, and the hill's turf for a roof.
    `door` is (y, height of its middle, radius), measured from the foot of the house. Windows are the same."""
    doors = [] if not door else [door] if np.ndim(door) == 1 else list(door)
    holes = doors + [w[:3] for w in windows]
    c = Clay((x - 62, y - wide / 2 - 14, foot - 8), (x + 62, y + wide / 2 + 14, foot + high + 14), 4.6 * coarse)

    def face(p):
        # Broad strokes of a trowel, not noise.
        a, b = p[..., 1] - y, p[..., 2] - foot
        flat = loaf(a, b, wide, high)
        bulge = 30 * np.clip(1 - (a / (wide * .56)) ** 2, 0, 1) * np.clip(1 - (b / (high * 1.06)) ** 2, 0, 1)
        stroke = noise.value(np.stack([p[..., 0] * 0, p[..., 1] * .017, p[..., 2] * .012], -1).reshape(-1, 3), seed + 3).reshape(a.shape)
        slab = np.abs(p[..., 0] - x + bulge + 3.4 * stroke) - 24
        r = 13.
        return np.hypot(np.maximum(flat + r, 0), np.maximum(slab + r, 0)) - r + np.minimum(np.maximum(flat, slab) + r, 0)
    c.add(face, c.low, c.low + c.dims * c.voxel, 0)
    for a, b, r in holes:
        c.cut(lambda p, a=a, b=b, r=r: np.maximum(np.hypot(p[..., 1] - y - a, p[..., 2] - foot - b) - r, -(p[..., 0] - x + 90)), (x - 70, y + a - r, foot + b - r), (x + 62, y + a + r, foot + b + r), melt=9)
    if tear:
        c.cut(tear, c.low, c.low + c.dims * c.voxel, melt=5)
    model.clay(c, {0: COB}, keep=lambda p: p[:, 0] < x + 12)
    if turf:
        grow = 1.075
        t = Clay((x - brow - 44, y - wide * .62, foot + high * .30), (x + 170, y + wide * .62, foot + high * 1.26), 5. * coarse)

        def sod(p):
            a, b = p[..., 1] - y, p[..., 2] - foot
            flat = np.stack([p[..., 0] * .016, a * .020, b * .020], -1).reshape(-1, 3)
            lump = noise.fbm(flat, 2, seed + 11).reshape(a.shape)
            fine = noise.ridged(flat * 3.1, 1, seed + 5).reshape(a.shape)
            over = loaf(a, b, wide * grow, high * grow) - 13 * lump - 6 * fine
            under = loaf(a, b, wide * grow - 62, high * grow - 34)
            hang = foot + high * (.60 + .11 * np.sin(a * .031 + seed) + .05 * np.sin(a * .083 + seed * 2)) - p[..., 2]
            front = (x - brow + 10 * lump) - p[..., 0]
            return np.maximum.reduce([over, -under, hang * .8, front])
        t.add(sod, t.low, t.low + t.dims * t.voxel, 0)
        model.clay(t, {0: TURF}, keep=lambda p: p[:, 0] < x + 150)
        # Tufts hang over its edge, two rows of them, and every one is cut.
        for row, (scale, count) in enumerate(((1.085, 15), (1.01, 13))):
            for k in range(count):
                t = np.pi * (.17 + .66 * (k + .5 + rng.uniform(-.3, .3)) / count)
                a, b = np.sign(np.cos(t)) * np.abs(np.cos(t)) ** .8 * wide / 2 * scale, np.abs(np.sin(t)) ** .8 * high * scale
                w, long = rng.uniform(15, 25), rng.uniform(30, 58) * (1. if row else .8)
                lean = np.cos(t) * .35 + rng.normal(0, .08)
                shape = np.array([(-w, 8), (w, 8), (w * .86, -long * .5), (w * .1, -long), (-w * .82, -long * .55)]) @ np.array([(np.cos(lean), np.sin(lean)), (-np.sin(lean), np.cos(lean))])
                plate(model, shape + (y + a, foot + b), MOSS, rng, front=x - brow - 2 - 9 * row + rng.uniform(-5, 5), deep=13, tilt=(0, .22), bevel=3.6, inset=0, grain=0, light=(.9, 1.06)[row])
    if stones:
        # Where the plaster has come off, the wall behind it shows.
        for a, b in stones if stones is not True else ():
            face_ = 30 * max(1 - (a / (wide * .56)) ** 2, 0) * max(1 - (b / (high * 1.06)) ** 2, 0)
            for shape in mosaic(rng, (y + a - 34, foot + b - 24), (y + a + 34, foot + b + 24), (30, 21), gap=3.2, lost=0):
                m = shape.mean(0) - (y + a, foot + b)
                if np.hypot(m[0] / 36, m[1] / 26) < 1:
                    plate(model, shape, FIELD, rng, front=x - 24 - face_ - rng.uniform(3, 7), deep=16, bevel=3, inset=0, grain=0)
        a = y - wide / 2 - 6
        while a < y + wide / 2 - 10:
            w = min(rng.uniform(40, 78), y + wide / 2 + 6 - a)
            h = rng.uniform(26, 48)
            m = a + w / 2 - y
            if not any(abs(m - d[0]) < d[2] * .92 + w * .4 and d[1] - d[2] < 40 for d in doors):
                bulge = 30 * max(1 - (m / (wide * .56)) ** 2, 0)
                mason.block(model, (x - 28 - bulge, a + w / 2, foot + h / 2 - 3), (17, w / 2 - 1.6, h / 2), FIELD, rng, spin=(rng.normal(0, 3) - m * .06, rng.normal(0, 2), rng.normal(0, 2)), wonky=(.03, .06, .12), chips=1 + int(rng.random() < .4), taper=.06)
            a += w
    return x - 24 - 30


def lantern(model, rng, at, size=1., hook=None):
    """An iron cage with a flame of glass. It hangs from `hook`, a height, or stands."""
    x, y, z = at
    s = size
    core = Stuff(0xffb04a, glow=2.3, tip=0xfff0be, wear=0, line=0, top=0, vary=(0, 0, 0), mottle=0, rough=.5)
    mason.lathe(model, (x, y, z), [(0, 3 * s, 0), (6.5 * s, 6 * s, 0), (8.5 * s, 14 * s, 0), (6 * s, 24 * s, 0), (0, 30 * s, 0)], core, rng, sides=8)
    for k in range(4):
        a = np.radians(45 + 90 * k)
        b = np.array([x + np.cos(a) * 11.5 * s, y + np.sin(a) * 11.5 * s])
        mason.block(model, (*b, z + 16 * s), (1.7 * s, 1.7 * s, 15 * s), IRON, rng, bevel=.6, inset=0, chips=0, wonky=(0, 0, 0), grain=0, hide=())
    for h, half, thick in ((0, 14.5, 2.4), (32, 15.5, 2.2)):
        mason.block(model, (x, y, z + h * s), (half * s, half * s, thick * s), IRON, rng, bevel=1.4, inset=0, chips=0, wonky=(0, 0, 0), grain=0, hide=())
    mason.lathe(model, (x, y, z + 34 * s), [(15.5 * s, 0, 1), (6 * s, 9 * s, .35), (3 * s, 12 * s, 1), (0, 13 * s, 0)], IRON, rng, sides=4, turned=np.pi / 4)
    if hook is not None:
        tube(model, rng, np.linspace((x, y, z + 45 * s), (x, y, hook), 4), 1.7, IRON, sides=5)


def pot(model, rng, at, r, high, stuff=CLAYPOT):
    mason.lathe(model, at, [(r * .55, 0, .3), (r * .92, high * .22, 0), (r, high * .46, 0), (r * .84, high * .72, 0), (r * .56, high * .86, .35), (r * .70, high * .97, 1), (r * .62, high, 1), (r * .46, high * .97, 0), (r * .42, high * .8, 0)],
                stuff, rng, sides=14, wobble=.02)


def barrel(model, rng, at, r=26., high=74.):
    tone = OAK.draw(rng)
    rows = [(r * .84, 0, 1), (r * .97, high * .22, 0), (r * 1.04, high * .5, 0), (r * .97, high * .78, 0), (r * .86, high, 1), (r * .76, high, .35), (r * .74, high - 5, 0), (0, high - 5, 0)]
    mason.lathe(model, at, rows, OAK, rng, sides=22, flutes=11, deep=1.6, tone=tone)
    for h, w in ((.15, .965), (.36, 1.045), (.66, 1.045), (.86, .965)):
        z = at[2] + high * h
        mason.lathe(model, (at[0], at[1], z), [(r * w - 2, -4, 0), (r * w + 1.6, -3.4, 1), (r * w + 1.6, 3.4, 1), (r * w - 2, 4, 0)], IRON, rng, sides=22)


def crate(model, rng, at, half, spin=0.):
    x, y, z = at
    h = half
    R = mason.turn(spin)
    mason.block(model, (x, y, z + h), (h * .93, h * .93, h * .96), DARKOAK, rng, spin=(spin, 0, 0), chips=0, inset=0, wonky=(0, 0, 0))
    for s in (-1, 1):
        for a, b, w, t in ((s * .86, 0, .14, 1.), (0, s * .86, 1., .14)):
            p = R @ np.array([-h * 1.0, a * h, 0])
            mason.block(model, (x + p[0], y + p[1], z + h + b * h), (h * .1, w * h, t * h), OAK, rng, spin=(spin, 0, 0), bevel=2, inset=0, chips=0, wonky=(0, .02, .02))


def toadstool(model, rng, at, r, high, *, lean=(0., 0.), cap=TEAL, dots=SPOT, count=7, glow=1.):
    """A bent stem with a fat foot, and a cap as wide as a cart wheel. The glowing kind is brightest where the cap is thin."""
    at, lean = np.asarray(at, np.float64), np.asarray(lean, np.float64)
    top = at + (lean[0] * high, lean[1] * high, high)
    side = rng.choice([-1, 1]) * high * .055
    line = bend([at - (0, 0, 4), at + (lean[0] * high * .15, lean[1] * high * .1 + side, high * .34), at + (lean[0] * high * .6, lean[1] * high * .55 + side * .9, high * .70), top], 5)
    first = len(model.parts['point'])
    tube(model, rng, line, r * np.array([.40, .33, .235, .19, .17, .16, .155, .155, .17, .22]), STEM, sides=12)
    # A torn skirt below the cap.
    q = line[-4]
    big = r > 80
    rows = [(.15, .16, 0), (.20, .08, 0), (.255, -.02, 0), (.285, -.13, 1), (.255, -.13, .35), (.15, -.02, 0)] if big else [(.17, .13, 0), (.30, .02, 0), (.38, -.13, 1), (.34, -.13, .35), (.16, .02, 0)]
    mason.lathe(model, q, [(a * r, b * r, e) for a, b, e in rows], STEM, rng, sides=22 if big else 14, wobble=.10, flutes=9 if big else 0, deep=r * .012, turned=rng.uniform(0, 3))
    if cap.glow:
        for dye, shine, p in list(zip(model.parts['dye'], model.parts['glow'], model.parts['point']))[first:]:
            t = np.clip((p[:, 2] - at[2]) / high, 0, 1) ** 2.6
            dye[:] = mix(dye, linear(0x4fbfa8), .75 * t)
            shine[:] = .30 * glow * t
    rows = [(.12, -.02, 0), (.60, -.13, 0), (.92, -.17, 0), (1.0, -.12, 1), (.99, -.02, .35), (.92, .17, 0), (.78, .35, 0), (.57, .50, 0), (.32, .60, 0), (.0, .635, 0)]
    tilt = lean * .55
    mason.lathe(model, top, [(a * r, b * r, e) for a, b, e in rows], cap, rng, sides=40 if big else 28, flutes=11 if big else 14, deep=r * (.026 if big else .018), lean=tilt, wobble=.045 if big else .03, low=top[2] - r * .2, high=top[2] + r * .7)
    p, dye, shine = (model.parts[k][-1] for k in ('point', 'dye', 'glow'))
    q = np.hypot(p[:, 0] - top[0] - tilt[0] * (p[:, 2] - top[2]), p[:, 1] - top[1] - tilt[1] * (p[:, 2] - top[2])) / r
    if cap.glow:
        thin = step(.50, 1.02, q)
        dye[:] = mix(dye * .72, linear(0x45bfa5), .80 * thin)
        shine[:] = glow * (.02 + .34 * thin ** 1.5)
    else:
        dye[:] = dye * (1 - .22 * step(.35, 0, q))[:, None]
    for k in range(count):
        # Spots: a big one near the top, and smaller ones towards the rim.
        belt = 0 if k == 0 else (1 if k < 4 else 2)
        d = (.12, .52, .83)[belt] + rng.uniform(-.05, .05)
        a = {0: 0, 1: k * 2.09, 2: k * 1.6 + .5}[belt] + rng.uniform(-.3, .3) + np.pi
        s = r * (.17, .12, .08)[belt] * rng.uniform(.85, 1.2)
        h = np.interp(d, [0, .32, .57, .78, .92, 1.], [.635, .60, .50, .35, .17, -.05]) * r
        slope = np.interp(d, [0, .3, .55, .76, .91], [0, .28, .62, 1.05, 1.7])
        n = np.array([np.cos(a) * slope, np.sin(a) * slope, 1.])
        n /= np.linalg.norm(n)
        p = top + (np.cos(a) * d * r + tilt[0] * h, np.sin(a) * d * r + tilt[1] * h, h)
        button(model, rng, p - n * 1.4, n, s, r * .035 + 1.6, dots, glow)


def button(model, rng, at, way, r, high, stuff, glow=1., sides=10):
    """A flat round bump on a surface."""
    u = np.cross(way, (.2, .9, .35))
    u /= np.linalg.norm(u)
    v = np.cross(way, u)
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False)[:, None]
    round_ = np.cos(a) * u + np.sin(a) * v
    p = np.concatenate([at + round_ * r, at + round_ * r * .82 + way * high * .8, [at + way * high]]).astype(np.float32)
    n = np.concatenate([round_ * .8 + way * .6, round_ * .3 + way, [way]]).astype(np.float32)
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    i = np.arange(sides)
    j = (i + 1) % sides
    quads = np.stack([i, j, j + sides, i + sides], -1)
    tris = np.stack([i + sides, j + sides, np.full(sides, 2 * sides)], -1)
    if np.cross(p[quads[0, 1]] - p[quads[0, 0]], p[quads[0, 3]] - p[quads[0, 0]]) @ n[0] < 0:
        quads, tris = quads[:, ::-1], tris[:, ::-1]
    dye = stuff.paint(stuff.draw(rng), p, n, np.full(len(p), .6), np.zeros(len(p)), np.zeros(len(p)), 3)
    model.join(tris, quads, point=p, normal=n, dye=dye, rough=stuff.rough, metal=stuff.metal if stuff.selector >= 0 else 0., spec=stuff.spec, selector=stuff.selector, glow=stuff.glow * glow, wear=stuff.wear)


def washing(model, rng, a, b, things, *, sag=34., glow=.10):
    """A line from a to b with (kind, share of the way, width, length, color) on it."""
    a, b = np.asarray(a, np.float64), np.asarray(b, np.float64)

    def at(t):
        return a + (b - a) * np.asarray(t)[..., None] - np.array([0, 0, 4 * sag]) * (np.asarray(t) * (1 - np.asarray(t)))[..., None]
    tube(model, rng, at(np.linspace(0, 1, 22)), 1.7, ROPE, sides=5)
    long = np.linalg.norm(b - a)
    for kind, t, wide, high, color in things:
        fabric = TROUSERS if kind == 'trousers' else Fabric('WashedLinen')
        half = wide / long / 2
        sway = rng.uniform(-.5, .5)
        parts = {'sheet': [(-1, 1, 0, 1, 1.)], 'trousers': [(-1, 1, 0, .30, 1.), (-1, -.10, .26, 1, .90), (.10, 1, .26, 1, .97)],
                 'shirt': [(-.62, .62, 0, 1, 1.), (-1.25, -.55, .02, .46, .8), (.55, 1.25, .02, .46, .8)]}[kind]
        for u0, u1, v0, v1, less in parts:
            cols, rows = max(6, int((u1 - u0) * wide / 9)), max(6, int((v1 - v0) * high / 7))
            u, v = np.meshgrid(np.linspace(u0, u1, cols), np.linspace(v0, v1, rows))
            top = at(t + np.clip(u, -1, 1) * half)
            fold = np.sin(u * 5.1 + sway * 6) * (1.5 + 5 * v)
            y = top[..., 1] + (np.clip(np.abs(u), 1, 9) - 1) * np.sign(u) * wide / 2 * .9 + sway * 14 * v * v
            z = top[..., 2] - v * high * less - (np.abs(u) > 1.02) * 0 - (np.maximum(np.abs(u) - .62, 0) * high * .34 if kind == 'shirt' else 0) + 2.6 * np.sin(u * 4 + t * 9) * v
            grid = np.stack([top[..., 0] + fold - 3, y, z], -1)
            base = linear(color)
            dye = base * (.86 + .20 * np.cos(u * 5.1 + sway * 6) * (.4 + .6 * v))[..., None]
            if kind == 'sheet':
                dye = np.where((np.abs(v - .86) < .035)[..., None], base * .45, dye)
            props.panel(model, grid, fabric=fabric, dye=np.clip(dye, .01, .8), glow=glow, thick=2.4)
        for s in (-1, 1):
            p = at(t + s * half * (.55 if kind == 'shirt' else .9))
            mason.block(model, p + (-2, 0, -1), (2.6, 1.8, 5), PEG, rng, bevel=.8, inset=0, chips=0, grain=0, wonky=(0, 0, 0), hide=())


def doll(model, rng, at, high, face, rag, *, fallen=False):
    """Carved with a knife, dressed in a rag, and always looking at the fire pit."""
    first = len(model.parts['point'])
    R = mason.turn(np.degrees(face)) @ (mason.turn(0, 0, 82) if fallen else np.eye(3))
    wood = Stuff(0x9a7a55, 0x86694a, vary=(4, .03, .05), line=.3, finish=Finish('Wood')).along(R[:, 2])
    cloth = Textile(rag, vary=(2, .02, .03), line=.2, fabric=Fabric('WashedLinen', axis='xyz'[np.argmax(np.abs(R[:, 2]))]))
    h = high
    mason.lathe(model, (0, 0, 0), [(h * .21, 0, 1), (h * .20, h * .05, .35), (h * .13, h * .34, 0), (h * .12, h * .50, 0), (h * .07, h * .58, 0)], cloth, rng, sides=9)
    mason.lathe(model, (0, 0, h * .56), [(h * .05, 0, 0), (h * .13, h * .09, 0), (h * .15, h * .20, 0), (h * .12, h * .33, 0), (h * .04, h * .41, 0), (0, h * .415, 0)], wood, rng, sides=10)
    for s in (-1, 1):
        tube(model, rng, [(0, s * h * .10, h * .47), (-h * .03, s * h * .22, h * .38), (-h * .07, s * h * .28, h * .26)], [h * .035, h * .03, h * .035], wood, sides=5, rotation=R)
        mason.block(model, (-h * .137, s * h * .055, h * .77), (h * .018, h * .022, h * .03), DARKOAK, rng, bevel=0, inset=0, grain=0, chips=0, hide=(), wonky=(0, 0, 0))
    for key in ('point', 'normal'):
        for part in model.parts[key][first:]:
            part[:] = part @ R.T.astype(np.float32) + (np.asarray(at, np.float32) + (0, 0, h * .17 * fallen) if key == 'point' else 0)


def bracket(model, rng, at, r, stuff=GHOST):
    """A shelf of fungus on a wall."""
    mason.lathe(model, at, [(r * .30, -r * .34, 0), (r * .78, -r * .16, 0), (r, 0, 1), (r * .97, r * .08, .35), (r * .70, r * .20, 0), (r * .25, r * .28, 0), (0, r * .29, 0)], stuff, rng, sides=20, back=False, wobble=.06, flutes=9, deep=r * .02)


def stroke(model, face, points, wide, stuff, lift, glow=None, light=1.):
    """A carved line on a stone. It gets thinner and never has one width."""
    points = np.asarray(points, np.float64)
    way = np.gradient(points, axis=0)
    way /= np.maximum(np.hypot(*way.T), 1e-6)[:, None]
    side = np.column_stack([-way[:, 1], way[:, 0]])
    w = np.interp(np.linspace(0, 1, len(points)), np.linspace(0, 1, len(wide)), wide)[:, None] / 2
    yz = np.stack([points - side * w, points + side * w], 1).reshape(-1, 2)
    p = np.column_stack([face(*yz.T) - lift, yz])
    i = np.arange(len(points) - 1) * 2
    quads = np.stack([i, i + 1, i + 3, i + 2], -1)
    a = p[quads[0]]
    if np.cross(a[1] - a[0], a[3] - a[0])[0] > 0:
        quads = quads[:, ::-1]
    g = stuff.glow if glow is None else np.repeat(glow, 2)
    model.join(np.zeros((0, 3), int), quads, point=p, normal=(-1, 0, 0), dye=np.tile(linear(stuff.base) * light, (len(p), 1)), rough=stuff.rough, metal=stuff.metal if stuff.selector >= 0 else 0., spec=stuff.spec, selector=stuff.selector, glow=g, wear=stuff.wear)


def stele(model, rng, y, wide, high, *, x=478., signs=(), lean=0., back=.055, fade=250.):
    """A tablet as tall as a house. Water is drawn on it, by somebody who wanted it to be found again."""
    w = wide / 2
    top = rng.uniform(-.25, .25) * w
    shape = np.array([(-w, 0), (w, 0), (w * .97, high * .55), (w * .84, high * .88), (w * .34 + top, high), (-w * .38 + top, high * .985), (-w * .88, high * .86), (-w * 1.02, high * .5)])
    shape[:, 0] += y + lean * shape[:, 1]
    middle = shape.mean(0)
    plate(model, shape, WET, rng, front=x, deep=46, tilt=(0, back), bevel=9, inset=8, grain=20, chips=1, low=-40, high=high)

    def face(a, b):
        return x + back * (b - middle[1])
    for line, w in signs:
        line = bend(np.asarray(line, np.float64), 6)
        at = np.column_stack([y + lean * line[:, 1] + line[:, 0], line[:, 1]])
        w = np.asarray(w, np.float64)
        stroke(model, face, at + (0, -2.6), w + 5, Stuff(0x8b9590, line=0, rough=.5), .5)
        stroke(model, face, at, w + 4.6, Stuff(0x1b2426, line=0), .8)
        # The water below wets the lowest signs, and they shine most.
        shine = np.clip(1.15 - at[:, 1] / fade, .10, 1.)
        stroke(model, face, at, w * .62, RUNE, 1.1, glow=1.5 * shine)


# ── Ground, banks and roots ────────────────────────────────────────────────

def around(shape, x1=9e9):
    """Keep a floor stone clear of the shaft and the crevasse."""
    middle = shape.mean(0)
    if middle[0] > 30:
        shape = beside(shape, (30, 0), 206)
    else:
        side = 1 if middle[1] > 0 else -1
        shape = clip(shape, (0, -side), -206) if abs(middle[1]) > 120 else None
    if shape is None or len(shape) < 3:
        return None
    if shape[:, 0].min() < 424 and shape[:, 1].max() > 350 and shape[:, 1].min() < 482:
        if middle[0] > 424 or shape[:, 0].max() > 470 and abs(middle[1] - 416) < 60:
            shape = clip(shape, (-1, 0), -424)
        elif middle[1] < 416:
            shape = clip(shape, (0, 1), 350)
        else:
            shape = clip(shape, (0, -1), -482)
    return shape if len(shape) > 2 else None


def ground(model, rng, *, slab=FLAG, rock=EARTH, bare=.0, size=(92, 148), x1=620.):
    """Flat stones trodden into the earth. The shell has the shaft, the crevasse and the cut below them."""
    shell.floor(model, rng, slab, rock, x1=-400, soil=SOIL)
    foot = np.array(root.path(0))

    def avoid(shape):
        shape = around(shape)
        return shape if shape is None else beside(shape, foot, 128)
    first = len(model.parts['point'])
    for shape in mosaic(rng, (-268, -1180), (x1, 1180), size, avoid=avoid):
        z = -abs(rng.normal(0, 1.8))
        plate(model, shape, slab, rng, front=z, deep=26, axis=2, tilt=rng.normal(0, .009, 2), chips=int(rng.random() < .35), low=-44, high=4)
    for at in model.parts['point'][first:]:
        # A chipped slab can throw a corner up, and people walk here.
        at[:, 2] = np.minimum(at[:, 2], 2.5)


def bank(model, rng, y0, y1, z0=0., z1=640., x=500., *, stuff=EARTH, deep=70, size=(120, 84), light=1.):
    """The hill itself: big, calm clods that lean on each other."""
    z = z0
    row = 0
    while z < z1 - 20:
        h = size[1] * rng.uniform(.85, 1.2)
        y = y0 + (row % 2) * size[0] * .55
        while y < y1 + size[0] * .3:
            w = size[0] * rng.uniform(.8, 1.45)
            mason.rock(model, (x + rng.uniform(-14, 22) + z * .03, y + w * .4, z + h * .82), (deep, w, h * 1.22), stuff, rng, cuts=7, lean=(-1.2, rng.uniform(-.2, .2), .25), spin=rng.uniform(-9, 9), hide=((1, 0, 0),), grain=40, bevel=8,
                       light=light * rng.uniform(.93, 1.05))
            y += w * 1.35
        z += h * 1.32
        row += 1


def tendrils(model, rng, lines, *, low=(400, -760, -10), high=(590, 760, 660)):
    """The great root's children have found the mortar."""
    c = Clay(low, high, 4.6)
    for points, r in lines:
        root.limb(c, rng, points, r, 4.6, 1000 * root.BARK, 6, 3)
    model.clay(c, root.BARK_PAINTS)


def fringe(model, rng, spots=(-905, -800, -655, -500, -442, 455, 515, 600, 740, 880, 1010)):
    """Roots and clods that hang into the picture from the cut above it: dark, near and quiet."""
    for y in spots:
        y = y + rng.uniform(-14, 14)
        long = rng.uniform(46, 150)
        line = bend([(-258, y, 668), (-266 + rng.uniform(-8, 8), y + rng.uniform(-14, 14), 648 - long * .4), (-270 + rng.uniform(-12, 12), y + rng.uniform(-28, 28), 642 - long * .8), (-268, y + rng.uniform(-40, 40), 638 - long)], 5)
        tube(model, rng, line, [rng.uniform(6, 11), 6, 1.8], BARK, sides=7, light=.34)
    for y in (-1010, -720, -560, 590, 770, 940):
        mason.rock(model, (-244, y + rng.uniform(-20, 20), 650), (30, rng.uniform(44, 84), rng.uniform(22, 44)), EARTH, rng, cuts=9, hide=((1, 0, 0), (0, 0, 1)), light=.5)


# ── What lies beyond ───────────────────────────────────────────────────────

GLASS = Stuff(0xffc067, glow=1.15, wear=0, line=0, top=0, vary=(3, .03, .05), mottle=0, rough=.6)
FARWALL = Stuff(0x75614a, 0x69604e, vary=(4, .03, .05), line=.2, finish=Finish('Rock'))
FARTRIM = Stuff(0x8b7a62, vary=(4, .03, .04), line=.2, glow=.10, finish=Finish('Stone'))
FARTURF = Stuff(0x5a5c3a, 0x66583a, vary=(4, .03, .04), line=.3, top=.4, finish=Finish('Grass'))


def beyond(y, z, x):
    """Where something stands at depth x that the camera sees at (y, z) of the back wall."""
    k = (x + 2600) / 3160
    return 60 + (y - 60) * k, 708 - (708 - z) * k


def far_home(made, rng, x, y, z, wide, high, *, lit=2, deep=110., pale=0., smoke=True):
    wall = Stuff(FARWALL.base, FARWALL.odd, vary=(4, .03, .05), line=.2, glow=.05 + pale, finish=Finish('Soil'))
    a = np.linspace(0, np.pi, 13)
    shape = np.column_stack([y + np.sign(np.cos(a)) * np.abs(np.cos(a)) ** .8 * wide / 2, z + np.sin(a) ** .8 * high])
    plate(made, shape, wall, rng, front=x, deep=deep, bevel=7, inset=0, grain=0)
    for a0 in range(9):
        # A thick sod roof that comes down to the shoulders.
        t0, t1 = (np.radians(16 + 148 * (a0 + k) / 9) for k in (0, 1))
        four = square([(y + np.sign(np.cos(t)) * np.abs(np.cos(t)) ** .8 * wide / 2 * q, z + np.sin(t) ** .8 * high * q) for t in (t0, t1) for q in (.93, 1.12 + rng.uniform(-.03, .04))])
        mason.hew(made, [(px, *c) for px in (x - 20, x + deep * .9) for c in four], FARTURF, rng, bevel=5, inset=0, grain=0, chips=0, wonky=(0, 0, 0))
    r = high * .27
    ring(made, rng, FARTRIM, x - 9, y - wide * .13, z + r + 1, r, r * .24, 16, 9, span=(-20, 200), bevel=2.4, inset=0, grain=0, chips=0, gap=1)
    plate(made, disc(y - wide * .13, z + r + 1, r, 14), DARKOAK, rng, front=x - 5, deep=14, bevel=3, inset=0, grain=0)
    for k in range(lit):
        q, (a, b) = high * .095, ((.24, .42), (.02, .72))[k]
        for s, t in ((-1, -1), (-1, 1), (1, -1), (1, 1)):
            four = np.array([(s * .10, t * .10), (s * 1.0, t * .10), (s * .74, t * .74), (s * .10, t * 1.0)]) * q + (y + wide * a, z + high * b)
            plate(made, four if s * t > 0 else four[::-1], GLASS, rng, front=x - 6, deep=8, bevel=.8, inset=0, grain=0)
    if smoke:
        mason.block(made, (x + 50, y + wide * .22, z + high * 1.12), (13, wide * .07, high * .16), FARTRIM, rng, spin=(0, 0, 4), bevel=3, inset=0, grain=0, hide=())


def far_forest(rng, layer):
    """Where the archive ended: mushrooms as high as towers, and a last light among them."""
    made = Model(f'DeepFar{layer:02d}')
    for shape in mosaic(rng, (600, -1500), (2400, 1500), (170, 260), gap=6):
        plate(made, shape, FLAG, rng, front=-2 - abs(rng.normal(0, 2)), deep=20, axis=2, bevel=6, inset=0, grain=0)
    rows = ((940, .0, (( 120, 300, 104), (330, 210, 78), (505, 330, 130), (-160, 250, 92), (-420, 330, 120), (720, 260, 110))),
            (1350, .05, ((-620, 330, 130), (-330, 300, 118), (-60, 380, 150), (215, 330, 112), (430, 420, 165), (690, 340, 130), (960, 390, 150))),
            (1880, .10, tuple((y + rng.uniform(-50, 50), rng.uniform(330, 470), rng.uniform(120, 185)) for y in range(-1200, 1400, 230))),
            (2350, .16, tuple((y + rng.uniform(-50, 50), rng.uniform(330, 480), rng.uniform(120, 190)) for y in range(-1500, 1700, 210))))
    for x, pale, spots in rows:
        for k, (y, high, r) in enumerate(spots):
            cap = Stuff((0x6d4a3c, 0x7d7058, 0x5f5a48)[k % 3], vary=(4, .03, .04), line=.3, top=.3, finish=Finish('Leaf'))
            toadstool(made, rng, (x + rng.uniform(-40, 40), y, 0), r, high, lean=rng.uniform(-.06, .06, 2), cap=cap, dots=Stuff(0xa89a7c, line=.1, finish=Finish('Leaf')), count=0 if x > 1500 else 5)
            for part, dye in list(zip(made.parts['glow'], made.parts['dye']))[-(1 if x > 1500 else 6):]:
                part[:] = np.maximum(part, .03 + pale)
            if k % 2 == 0:
                toadstool(made, rng, (x - 60, y + rng.uniform(-130, 130), 0), 24, 60, lean=(0, .1), count=3, glow=1.3)
    for y in range(-1500, 1600, 200):
        mason.rock(made, (2050 + rng.uniform(-40, 40), y + rng.uniform(-40, 40), 40), (80, 150, rng.uniform(70, 130)), FARWALL, rng, cuts=8, hide=((1, 0, 0), (0, 0, -1)), grain=0)
    haze(made, (330, 420), (0x4d4526, 0xcfa85a, 0xffeab0), wide=820)
    return made


def far_pipes(rng, layer):
    """It was not the first one. They lie on the far hills like broken pipes."""
    made = Model(f'DeepFar{layer:02d}')
    for shape in mosaic(rng, (620, -200), (2400, 1500), (170, 260), gap=6):
        plate(made, shape, FLAG, rng, front=-2 - abs(rng.normal(0, 2)), deep=20, axis=2, bevel=6, inset=0, grain=0)
    for x, top, pale in ((1200, 262, 0), (1700, 250, .05), (2200, 150, .12)):
        hill = Stuff(0x5f5046, 0x57504c, vary=(4, .03, .04), line=.2, glow=pale, finish=Finish('Rock'))
        for y in np.arange(110, 1600, 150):
            mason.rock(made, (x + rng.uniform(-30, 30), y + rng.uniform(-30, 30), top * .36), (110, 124, top * .60 * rng.uniform(.85, 1.1)), hill, rng, cuts=9, grain=0, bevel=9)
    for at, r, n, way, pale in (((1150, 380, 340), 88, 4, (20, -6, 8), .04), ((1640, 790, 352), 104, 5, (-34, 4, -20), .12)):
        first = len(made.parts['point'])
        stone = Stuff(0x7d858c, 0x6b757d, vary=(5, .03, .04), line=.24, glow=pale, finish=Finish('Stone'))
        for i in range(n):
            ring(made, rng, stone, i * 62, 0, 0, r, 32, 58, 11, span=(8 * i, 360 + 8 * i - (62 if i == 0 else 0)), high=1.12, chips=0, inset=0, grain=0, hide=())
        mason.block(made, (n * 62, 0, 0), (3, r + 14, r + 22), Stuff(0x17131a, line=0, glow=0), rng, chips=0, bevel=0, inset=0, hide=())
        pose(made, first, (0, 0, 0), mason.turn(*way), at)
    haze(made, (430, 430), (0x2c6e62, 0xe0aa66, 0xffe6b4), wide=900, glow=2.2)  # Cold behind the keeper, warm behind the homes.
    return made


def haze(made, at, colors, *, wide=720., glow=1.25):
    """The last thing that can be seen. It is brightest behind `at`, a place on the back wall."""
    y, z = np.meshgrid(np.linspace(-2400, 2400, 64), np.linspace(-60, 800, 26))
    y0, z0 = beyond(*at, 2620)
    sun = np.exp(-((y - y0) / wide) ** 2 - ((z - z0) / 330) ** 2)
    core = np.exp(-((y - y0) / (wide * .42)) ** 2 - ((z - z0) / 170) ** 2)
    dye = mix(np.broadcast_to(linear(colors[0]), (*y.shape, 3)), np.broadcast_to(linear(colors[1]), (*y.shape, 3)), np.clip(.06 + .85 * sun, 0, 1))
    dye = mix(dye, np.broadcast_to(linear(colors[2]), dye.shape), np.clip(core, 0, 1))
    props.sheet(made, np.stack([np.full_like(y, 2620.), y, z], -1), dye=dye, glow=glow, wear=0, rough=1)


def far_dusk(rng, layer):
    """The same street as in layer 4, and nobody has lit a lamp."""
    return far(rng, layer, lit=0, most=-30, colors=(0x2c3038, 0x8d8a78, 0xd8d2b4))


def far(rng, layer, *, lit=1, most=9e9, colors=(0x5a3d22, 0xe89a48, 0xffdc9a)):
    """The street goes on. Homes on both sides of it, terraces behind them, and one bright place at its end."""
    made = Model(f'DeepFar{layer:02d}')
    for shape in mosaic(rng, (600, -1500), (2400, min(most, 1500)), (150, 240), gap=6):
        plate(made, shape, FLAG, rng, front=-2 - abs(rng.normal(0, 2)), deep=20, axis=2, bevel=6, inset=0, grain=0)
    for x, high, pale, spots in ((1480, 92, .05, range(-1500, 1500, 170)), (1960, 128, .10, range(-1800, 1800, 190)), (2380, 170, .16, range(-2100, 2100, 220))):
        for y in spots:
            if y > most or x == 1480 and -440 < y < -60:
                continue  # The stairs are here.
            mason.rock(made, (x + rng.uniform(-20, 30), y + rng.uniform(-30, 30), high * .35), (70, 130, high * .75), Stuff(FARWALL.base, FARWALL.odd, vary=(4, .03, .05), line=.2, glow=.04 + pale, finish=Finish('Rock')), rng, cuts=8, lean=(-.8, 0, .4),
                       spin=rng.uniform(-8, 8), hide=((1, 0, 0), (0, 0, -1)), grain=0)
    for x, z, w, h, pale, spots in ((1010, 0, 270, 236, .02, (-740, 560)), (1500, 88, 210, 176, .06, (-960, -690, -292, 232, 470, 800)), (1980, 126, 160, 136, .12, (-1200, -900, -640, -440, -270, 60, 290, 520, 780, 1050)),
                                    (2400, 166, 118, 102, .20, range(-1400, 1500, 165))):
        for y in spots:
            if y < most:
                far_home(made, rng, x + rng.uniform(-20, 20), y + rng.uniform(-14, 14), z - 4, w * rng.uniform(.88, 1.12), h * rng.uniform(.85, 1.15), lit=lit and 1 + int(rng.random() < .45), pale=pale, smoke=rng.random() < .7)
    # Stairs lead up to one of the doors, between two lamps.
    for i in range(6):
        mason.block(made, (1290 + i * 36, -262 + i * 2, i * 15 + 4), (30, 104 - 3 * i, 8.5), FARTRIM, rng, inset=0, grain=0, bevel=3.4, hide=((1, 0, 0), (0, 0, -1)))
    for side in (-1, 1):
        for i in range(3):
            mason.rock(made, (1330 + i * 70, -262 + side * (150 + rng.uniform(-6, 14)), 16 + i * 30), (50, 46, 30 + i * 22), FARWALL, rng, cuts=8, hide=((1, 0, 0), (0, 0, -1)), grain=0)
        y0 = -262 + side * 118
        tube(made, rng, bend([(1262, y0, 0), (1262, y0 + 2, 70), (1262, y0 - side * 4, 122), (1258, y0 - side * 22, 134)], 4), 4.2, DARKOAK, sides=6)
        if lit:
            lantern(made, rng, (1258, y0 - side * 24, 92), .85)
    haze(made, (-190, 440), colors)
    return made


# ── The four halls ─────────────────────────────────────────────────────────

def vault(model, rng, edge, *, x=520., y0=-1200., y1=1200., stuff=EARTH):
    """The roof of the cave. `edge` gives the height where it ends, for any y."""
    y = y0
    while y < y1:
        w = rng.uniform(62, 118)
        z = edge(y + w * .7)
        while z < 640:
            h = rng.uniform(44, 74)
            mason.rock(model, (x + rng.uniform(-26, 26), y + w * .7 + rng.uniform(-10, 10), z + h * .8), (84, w * rng.uniform(.9, 1.15), h), stuff, rng, cuts=9, lean=(-.7, 0, -.5), spin=rng.uniform(-10, 10), hide=((1, 0, 0), (0, 0, 1)), grain=36, bevel=7, light=.92)
            z += h * 1.25
        y += w * 1.35
    # Smaller pieces break its line.
    y = y0
    while y < y1:
        w = rng.uniform(20, 46)
        mason.rock(model, (x - 40 + rng.uniform(-22, 22), y, edge(y) + rng.uniform(-22, 26)), (38, w, rng.uniform(20, 46)), stuff, rng, cuts=9, lean=(-.6, 0, -.6), hide=((1, 0, 0), (0, 0, 1)), grain=0, bevel=4.5, light=.92)
        y += w * rng.uniform(1.5, 4.5)


def balcony(model, rng, x0, x1, y, wide, z):
    for k in range(int(wide / 24)):
        a = y - wide / 2 + 12 + k * 24
        mason.block(model, ((x0 + x1) / 2 + rng.uniform(-3, 2), a, z), ((x1 - x0) / 2, 10.8, 4.6), OAK, rng, spin=(rng.normal(0, .6), 0, rng.normal(0, .8)), bevel=2.2, inset=0, chips=0, hide=())
    mason.block(model, (x0 + 6, y, z - 10), (6, wide / 2 + 6, 6.5), DARKOAK, rng, bevel=2.6, inset=0, chips=0, hide=())
    for s in (-1, 1):
        a = y + s * (wide / 2 - 6)
        tube(model, rng, np.linspace((x0 + 8, a, z - 12), (x1 - 4, a, z - 74), 4), 6, DARKOAK, sides=6)
        mason.block(model, (x0 + 5, a, z + 33), (4.6, 4.8, 33), OAK, rng, bevel=2, inset=0, chips=0, hide=(), spin=(0, 0, s * 1.5))
    for h in (30, 62):
        mason.block(model, (x0 + 5, y, z + h), (3.6, wide / 2 + 4, 4.2), OAK, rng, bevel=1.8, inset=0, chips=0, hide=(), spin=(0, 0, rng.normal(0, .9)))
    mason.block(model, (x0 + 5, y + 4, z + 30), (3.4, 3.6, 28), OAK, rng, bevel=1.8, inset=0, chips=0, hide=(), spin=(0, 0, -3))


def ladder(model, rng, foot, head, wide=34.):
    foot, head = np.asarray(foot, np.float64), np.asarray(head, np.float64)
    long = np.linalg.norm(head - foot)
    for s in (-1, 1):
        tube(model, rng, bend([foot + (0, s * wide * .56, 0), (foot + head) / 2 + (2, s * wide * .5, 0), head + (0, s * wide * .46, 0)], 4), [4.2, 3.6, 3.2], OAK, sides=6)
    for t in np.arange(.09, .97, 30 / long):
        p = foot + (head - foot) * t
        mason.block(model, p + (-1, 0, 0), (2.8, wide * .60, 3.2), OAK, rng, bevel=1.3, inset=0, chips=0, hide=(), spin=(0, 0, rng.normal(0, 2)))


def chimney(model, rng, at, high):
    x, y, z = at
    k = 0
    while k < high:
        h = rng.uniform(22, 32)
        w = 27 - 7 * k / high
        for s in (-1, 1):
            mason.block(model, (x + rng.uniform(-2, 2), y + s * w * .55 + k * .05, z + k + h / 2), (w, w * .53, h / 2 - 1), FIELD, rng, spin=(rng.uniform(-5, 5), 0, rng.uniform(-2, 2)), chips=1, hide=(), bevel=4)
        k += h
    mason.block(model, (x, y + high * .05, z + k + 3), (28, 29, 5), TRIM, rng, hide=(), chips=1, inset=0)
    pot(model, rng, (x, y + high * .05, z + k + 6), 13, 30)


def street(hall, rng, lamps):
    """Layer 4. Families lived here. The washing is still out."""
    vault(hall, rng, lambda y: np.interp(y, [-1200, -790, -710, -650, -80, 0, 120, 190, 500, 600, 1200], [330, 330, 420, 532, 552, 470, 470, 540, 536, 400, 330]) + 12 * np.sin(y * .031), x=560)
    bank(hall, rng, -1240, -700, x=540)
    bank(hall, rng, 590, 1240, x=530)
    for y, z, w, h in ((-655, 30, 62, 58), (-648, 118, 50, 50), (-668, 206, 58, 56), (-650, 300, 46, 44)):
        mason.rock(hall, (560, y, z), (60, w, h), EARTH, rng, cuts=9, lean=(-.9, .5, .3), spin=rng.uniform(-9, 9), hide=((1, 0, 0),), bevel=7)
    bank(hall, rng, 520, 660, 200, 640, x=640)
    # The house on the left: a door for the street, and one for the loft.
    home(hall, rng, -425, 330, 408, door=(-50, 104, 90), windows=[(79, 146, 29), (22, 292, 55), (-78, 280, 25)], seed=4, stones=((40, 30), (132, 70), (-130, 210), (112, 262)))
    ring(hall, rng, TRIM, 432, -475, 104, 91, 27, 44, 13, span=(-30, 210))
    round_door(hall, rng, 476, -475, 104, 88, Stuff(0x4c6a5b, 0x5a6a50, vary=(4, .04, .05), line=.34, finish=Finish('Wood')))
    mason.block(hall, (432, -475, 7), (30, 84, 8), TRIM, rng, chips=1)
    ring(hall, rng, OAK, 440, -403, 292, 55, 15, 34, 11, span=(-90, 270), bevel=3.5, inset=0, chips=0)
    round_door(hall, rng, 478, -403, 292, 53, Stuff(0x6f8a8c, 0x64807c, vary=(4, .04, .05), line=.34, finish=Finish('Wood')), planks=5, hinge=-1)
    lit_window(hall, rng, 474, -346, 146, 28)
    lit_window(hall, rng, 478, -503, 280, 24)
    balcony(hall, rng, 392, 470, -386, 176, 224)
    ladder(hall, rng, (376, -252, 0), (398, -284, 236))
    chimney(hall, rng, (560, -470, 380), 78)
    lantern(hall, rng, (398, -440, 172), 1.0, 222)
    washing(hall, rng, (452, -300, 408), (404, -54, 452), [('sheet', .17, 54, 92, 0x35456b), ('shirt', .42, 46, 66, 0xa8452f), ('trousers', .64, 40, 78, 0x8f7f63), ('sheet', .84, 30, 44, 0xc08a34)])
    # The house on the right: somebody left in a hurry, and the lamp still burns.
    home(hall, rng, 378, 344, 322, door=(-88, 100, 88), windows=[(76, 182, 35)], seed=9, stones=((30, 60), (118, 130), (20, 246)))
    ring(hall, rng, TRIM, 432, 290, 100, 89, 26, 44, 13, span=(-28, 208))
    mason.block(hall, (432, 290, 6), (28, 82, 8), TRIM, rng, chips=1)
    round_door(hall, rng, 452, 290, 100, 85, Stuff(0x47596e, 0x4d6470, vary=(4, .04, .05), line=.34, finish=Finish('Wood')), ajar=-58, hinge=-1)
    lit_window(hall, rng, 480, 454, 182, 34)
    parlour(hall, rng, 292)
    barrel(hall, rng, (440, -196, 0))
    crate(hall, rng, (462, -142, 0), 24, 14)
    pot(hall, rng, (414, -160, 0), 15, 40)
    toadstool(hall, rng, (452, 612, 0), 58, 168, lean=(-.10, -.12))
    toadstool(hall, rng, (420, 676, 0), 38, 98, lean=(-.05, .12), count=5)
    toadstool(hall, rng, (404, 566, 0), 21, 46, lean=(0, .1), count=4)
    toadstool(hall, rng, (430, -640, 0), 48, 128, lean=(-.08, .10))
    toadstool(hall, rng, (404, -590, 0), 23, 52, lean=(0, -.12), count=4)
    toadstool(hall, rng, (430, -735, 0), 76, 236, lean=(-.05, -.06), cap=UMBER, dots=CREAM)
    tendrils(hall, rng, [([(460, -60, 660), (436, -170, 574), (424, -330, 548), (424, -480, 560), (424, -600, 520), (430, -668, 380), (430, -690, 170), (420, -700, -8)], 13),
                         ([(470, 170, 660), (440, 250, 570), (430, 380, 520), (425, 500, 476), (420, 580, 380), (440, 566, 200), (420, 590, -8)], 13),
                         ([(425, 500, 476), (420, 610, 440), (424, 700, 330), (420, 742, 170), (404, 756, -8)], 8)])
    lamps[0] = rig.key('warrens', .48, at=(780, -170, 590), aim=(-60, -80, 40), cone=(24, 46), color=SUN)
    lamps += [rig.key('warrens', .42, at=(860, 215, 575), aim=(-20, 330, 30), cone=(16, 34), color=SUN)]
    lamps += [rig.window('warrens', -185, 330, 170, 420, shadow=True), rig.window('warrens', 262, 420, 130, 240, share=.6)]
    lamps += [rig.torch('warrens', (352, -440, 190), .4), Lamp((560, 318, 160), 0xffb45c, 17 * rig.BALL, 12, role='F')]


def forest(hall, rng, lamps):
    """Layer 5. The growth has closed over the archive, and somebody sets the dolls round the fire again."""
    vault(hall, rng, lambda y: np.interp(y, [-1200, -560, -330, -190, 0, 120, 200, 560, 640, 1200], [330, 350, 420, 520, 480, 480, 545, 540, 420, 330]) + 12 * np.sin(y * .027 + 1), x=570)
    bank(hall, rng, -1240, -400, x=590, size=(92, 66))
    bank(hall, rng, 650, 1240, x=548, size=(84, 62))
    # A home that nobody has opened since.
    home(hall, rng, -452, 300, 262, door=(-32, 92, 80), windows=[(86, 158, 28)], seed=14, stones=((46, 40), (30, 206), (-122, 150)))
    ring(hall, rng, TRIM, 436, -484, 92, 81, 25, 42, 12, span=(-28, 208))
    mason.block(hall, (612, -484, 92), (4, 90, 90), Stuff(0x1b1716, line=0), rng, chips=0, bevel=0, inset=0)
    round_door(hall, rng, 478, -484, 92, 78, Stuff(0x6b5a48, 0x5a5048, vary=(4, .04, .05), line=.34, finish=Finish('Wood')), missing=(3,))
    for a, b, t in ((-484, 118, -9), (-482, 66, 7)):
        mason.block(hall, (446, a, b), (5, 104, 11), OAK, rng, spin=(0, 0, t), bevel=3, inset=3, chips=1, hide=())
    lit_window(hall, rng, 478, -366, 158, 27, lit=0)
    # Its roof was only the beginning.
    toadstool(hall, rng, (552, -300, 0), 172, 392, lean=(-.06, .05), cap=UMBER, dots=CREAM, count=9)
    toadstool(hall, rng, (520, -590, 150), 96, 214, lean=(-.10, -.10), cap=GHOST, dots=CREAM, count=6)
    toadstool(hall, rng, (585, 236, 0), 112, 408, lean=(0, .06), cap=Stuff(0x7a6450, 0x6a5a50, vary=(4, .03, .04), line=.2, top=.2, finish=Finish('Leaf')), dots=CREAM)
    toadstool(hall, rng, (560, 590, 0), 150, 372, lean=(-.04, .08), cap=UMBER, dots=CREAM, count=9)
    toadstool(hall, rng, (470, 660, 0), 60, 176, lean=(-.06, -.05))
    toadstool(hall, rng, (430, -318, 0), 26, 74, lean=(-.05, .10), count=4)
    toadstool(hall, rng, (416, -350, 0), 15, 34, lean=(-.05, -.14), count=3)
    toadstool(hall, rng, (430, 590, 0), 30, 84, lean=(-.05, -.12), count=5)
    toadstool(hall, rng, (420, 632, 0), 17, 40, lean=(0, .16), count=3)
    for y, z, r in ((-262, 118, 34), (-246, 172, 26), (-268, 222, 20), (-690, 210, 48), (-668, 280, 34)):
        bracket(hall, rng, (512, y, z), r)
    for y, z, r in ((745, 236, 66), (800, 312, 50), (700, 372, 38), (838, 190, 40), (770, 408, 30), (905, 262, 58), (935, 350, 34)):
        bracket(hall, rng, (488, y, z), r)
    # The Wellspring stones: a mother and two children.
    for a, d, z in ((372, 150, 9), (372, 122, 24)):
        for k in range(5):
            w = d / 2.5
            mason.block(hall, (506 - z * .4, a - d + w * (k + .5), z), (74 - z, w / 2 - 1.5, 7.5), WET, rng, chips=int(rng.random() < .5), wonky=(.03, .02, .03))
    spiral = [(np.cos(t) * r, 216 + np.sin(t) * r) for t, r in zip(np.linspace(-1.57, 11.0, 26), np.linspace(33, 4, 26))]
    wave = lambda z, w=26, n=9: [(a, z + 6.5 * np.sin(a * .19)) for a in np.linspace(-w, w, n)]
    stele(hall, rng, 372, 104, 330, x=482, signs=[(spiral, (7, 8, 7, 5, 3)), ([(0, 182), (-7, 158), (6, 134), (-6, 108), (4, 84), (0, 62)], (7, 7, 6, 8, 9, 4)), ([(-30, 128), (-24, 96), (-29, 70)], (3, 7, 3)), ([(30, 142), (25, 110), (30, 80)], (3, 7, 3))])
    stele(hall, rng, 272, 78, 240, x=476, lean=-.045, signs=[(wave(166), (3, 7, 6, 7, 3)), (wave(140), (3, 7, 6, 7, 3)), (wave(114), (3, 8, 7, 8, 3)), ([(0, 100), (0, 74), (0, 58)], (3, 8, 2))])
    stele(hall, rng, 474, 82, 232, x=474, lean=.05, signs=[([(-25, 168), (-19, 142), (0, 131), (19, 142), (25, 168)], (3, 7, 9, 7, 3)), ([(-13, 170), (-8, 156), (0, 151), (8, 156), (13, 170)], (2, 5, 6, 5, 2)), ([(0, 114), (2, 88), (0, 62)], (2, 9, 2))])
    spring(hall, rng)
    pit(hall, rng, (430, -214, 0))
    tendrils(hall, rng, [([(460, -60, 660), (440, -160, 570), (430, -212, 500), (440, -190, 425), (444, -204, 372)], 10),
                         ([(470, 170, 660), (440, 262, 580), (436, 352, 556), (440, 410, 512), (446, 424, 452)], 10)])
    lamps[0] = rig.key('warrens', .58, at=(800, -120, 600), aim=(-60, -60, 40), cone=(28, 52), color=SUN)
    lamps += [rig.window('warrens', 380, 330, 380, 420, shadow=True), rig.window('warrens', -120, 380, 160, 300, share=.6)]
    lamps += [Lamp((436, 372, 44), 0x63ead0, 11 * rig.BALL, 14, role='F'), Lamp((396, -330, 96), 0x63ead0, 1.4 * rig.BALL, 10, role='F')]


def claw(k, y):
    """The middle of furrow `k`, and half of its width. Three claws made them, and they all end at the tunnel."""
    z = np.interp(y, *np.asarray(bend([(-235, 338), (-60, 306), (120, 264), (285, 206), (520, 104), (700, 8), (900, -110), (1300, -400)], 8)).T)
    return z + (k - 1) * (64 + 7 * np.sin(y * .006)), np.interp(y, [-235, -100, 300, 560, 700], [15, 13, 13, 12, 10]) * (.9, 1.2, .8)[k]


def torn(shape, rng, stray=3.):
    """What the three furrows leave of one stone or plank."""
    m = shape[:, 0].mean()
    rest, pieces = shape, []
    for k in range(3):
        z, w = claw(k, m)
        slope = (claw(k, m + 8)[0] - claw(k, m - 8)[0]) / 16
        way = np.array([-slope, 1.]) / np.hypot(slope, 1)
        at = way @ (m, z)
        if w < 1:
            continue
        pieces.append(clip(rest, way, at - w + rng.uniform(-stray, stray)))
        rest = clip(rest, -way, -(at + w) + rng.uniform(-stray, stray))
    return [q for q in pieces + [rest] if len(q) > 2 and area(q) > 90]


def pose(model, first, pivot, R, shift=(0, 0, 0)):
    """Moves everything since part `first`."""
    for key in ('point', 'normal'):
        for part in model.parts[key][first:]:
            part[:] = (part - np.asarray(pivot)) @ R.T + pivot + np.asarray(shift) if key == 'point' else part @ R.T


def quarry(model, rng, y0, y1, z0, z1, x=505., *, size=(124, 88), stuff=EARTH, light=1., pipe=None):
    """A wall of split stones, with the furrows ploughed straight through it. Stones next to the `pipe` had to make room."""
    if not pipe:
        mason.block(model, (x + 74, (y0 + y1) / 2, (z0 + z1) / 2), (30, (y1 - y0) / 2, (z1 - z0) / 2), FRESH, rng, chips=0, bevel=0, inset=0, grain=60, light=.8)
    for shape in mosaic(rng, (y0, z0), (y1, z1), size, gap=5., lost=0, stray=.95):
        m = shape.mean(0)
        push, tilt = 0., np.array([rng.normal(0, .07), rng.normal(.02, .06)])
        if pipe:
            way = m - pipe[:2]
            far_ = np.hypot(*way)
            way = way / max(far_, 1)
            if far_ < pipe[2] - 30:
                continue
            shape = clip(shape, -way, -(way @ pipe[:2] + pipe[2] + rng.uniform(-6, 14)))
            if len(shape) < 3 or area(shape) < 500:
                continue
            push = np.clip(1.6 - far_ / pipe[2] * .8, 0, 1)
            tilt = tilt + way * .62 * push * rng.uniform(.5, 1.3)
        near = min(abs(m[1] - claw(k, m[0])[0]) for k in range(3))
        plough = not pipe or m[0] > pipe[0]
        for piece in torn(shape, rng) if plough else [shape]:
            if narrow(piece) < 17:
                continue
            up = np.clip(1 - near / 120, 0, 1) * plough
            fresh = push > .45 and rng.random() < .45
            plate(model, piece, FRESH if fresh else FIELD if rng.random() < .2 else stuff, rng, front=x - rng.uniform(0, 26) - 16 * up - 50 * push * rng.uniform(.5, 1), deep=64, tilt=tilt, bevel=6, inset=5, grain=30, chips=int(rng.random() < .6), light=light)
            # Nothing leans over the place where people build.
            at = model.parts['point'][-1]
            at[:, 0] += max(374 - at[:, 0].min(), 0)


def moved(model, rng, y=-392., z=264.):
    """Dressed stone from another place. The hill has a pipe in it that nobody built here, and its floor lies askew."""
    r, high, roll, n = 142., 1.13, np.radians(-13), 13
    turned = np.array([(np.cos(roll), -np.sin(roll)), (np.sin(roll), np.cos(roll))])
    for i in range(15):
        t = i / 14
        x, mid = 370 + i * 60, np.array([y - 84 * t, z - 66 * t])
        a = np.linspace(0, 2 * np.pi, n + 1) + rng.uniform(-.09, .09) + i * .24
        light = 1. if i < 9 else .9
        for a0, a1 in zip(a, a[1:]):
            m = np.degrees((a0 + a1) / 2) % 360
            if i > 3 and 226 < m < 314 or i in (6, 7) and 52 < m < 128 or i == 0 and (30 < m < 78 or 150 < m < 172):
                continue
            pad = .013
            out = r + 38 * rng.uniform(.88, 1.14)
            four = square([turned @ (np.cos(b) * q, np.sin(b) * q * high) + mid for b in (a0 + pad, a1 - pad) for q in (r, out)])
            f = x + rng.uniform(-3, 3) - (rng.uniform(0, 7) if i == 0 else 0)
            mason.hew(model, [(px, *c) for px in (f, f + 57) for c in four], SLATE, rng, wonky=(0, .012, .012), chips=int(rng.random() < .5), hide=((1, 0, 0),), light=light)
            if i > 8:
                model.parts['glow'][-1] = np.full_like(model.parts['glow'][-1], .05 + .09 * (i - 8))
        # Its floor.
        if i > 0:
            cut = sorted(rng.uniform(-.55, .55, 2)) if i % 2 else [rng.uniform(-.3, .3)]
            for q0, q1 in zip([-.86, *cut], [*cut, .86]):
                if q1 - q0 < .12:
                    continue
                four = [turned @ (q * r, h * r * high) + mid for q in (q0 + .012, q1 - .012) for h in (-.72, -.60)]
                mason.hew(model, [(px, *c) for px in (x, x + 57) for c in square(four)], SLATE, rng, wonky=(0, .01, .01), chips=int(rng.random() < .3), light=light * .95)
    mason.block(model, (1290, y - 84, z - 66), (4, 240, 260), Stuff(0x0b0a0e, line=0, top=0), rng, chips=0, bevel=0, inset=0)
    # Day stands at the other end, and what stands in front of it is black.
    q, a = np.meshgrid(np.linspace(0, 1, 14), np.linspace(0, 2 * np.pi, 41))
    dye = mix(np.broadcast_to(linear(0xfff0c4), (*q.shape, 3)), np.broadcast_to(linear(0xa88a50), (*q.shape, 3)), np.clip(q * 1.25, 0, 1) ** 1.3)
    props.sheet(model, np.stack([np.full_like(q, 1274.), y - 70 + np.cos(a) * q * 200, z - 26 + np.sin(a) * q * 216], -1), dye=dye, glow=(1.5 - .9 * q).ravel(), wear=0, rough=1)
    keeper(model, rng, (y, z))
    mason.block(model, (560, y - 12, z - 190), (6, 128, 62), FRESH, rng, spin=(0, 0, -13), chips=0, bevel=0, inset=0, light=.5)
    # No light comes round it.
    ring(model, rng, FRESH, 566, y - 16, z - 12, 152, 330, 50, 11, high=high, chips=0, inset=0, grain=0, light=1.7, gap=-5.)


HIDE = Paint(0x060508, 0x100e13, 0x2c2830, jitter=0, edge=.4, wear=0, finish=Finish('Skin'))
HORN = Finish('Horn')
CLAWS = Paint(0x3a322c, 0x8a7a60, 0xc8b890, jitter=0, edge=.4, wear=0, finish=HORN)


def keeper(model, rng, mouth):
    """It is not human. It has three claws, and one hand already lies in the light."""
    y, z = mouth
    c = Clay((728, y - 214, z - 196), (1096, y + 100, z + 110), 6.6)
    a = lambda dx, dy, dz: np.array([dx, y + dy, z + dz], np.float64)

    def limb(p0, p1, r0, r1, part=0, melt=16.):
        low, high = np.minimum(p0, p1) - max(r0, r1) - 12, np.maximum(p0, p1) + max(r0, r1) + 12
        c.add(lambda p: capsule(p, p0, p1, r0, r1), low, high, part, melt=melt)
    limb(a(1030, -58, -22), a(1040, -152, -78), 44, 40)
    limb(a(1030, -46, -22), a(1040, 40, -80), 44, 38)
    # Its chest fills the pipe down to the floor.
    limb(a(1036, -128, -140), a(1036, 26, -140), 62, 58, melt=24)
    limb(a(1000, -54, -30), a(975, -52, 2), 40, 35)
    for k in range(9):
        # Bristles along its back.
        q = -150 + k * 24
        h = -78 + 62 * (1 - ((q + 54) / 98) ** 2)
        limb(a(1034, q, h + 24), a(1030, q * 1.10, h + 66 + 9 * (k % 2)), 9, 1.6, part=3, melt=6)
    # A long jaw, and two horns that touch the roof.
    limb(a(975, -52, -8), a(948, -54, -28), 27, 17)
    for s, tip in ((-1, 58), (1, 66)):
        limb(a(985, -52 + s * 26, 22), a(978, -52 + s * 56, 44), 11, 8, part=2)
        limb(a(978, -52 + s * 56, 44), a(968, -52 + s * 50, 44 + tip * .6), 8, 2.6, part=2)
    limb(a(1010, -128, -50), a(905, -146, -46), 30, 23)
    limb(a(905, -146, -46), a(836, -122, -82), 22, 19)
    limb(a(836, -122, -82), a(806, -112, -90), 22, 19, melt=10)
    for k, (dy, long) in enumerate(((-36, 58), (-4, 72), (30, 60))):
        p0, p1 = a(806, -112 + dy * .45, -88), a(806 - long * .55, -112 + dy, -80)
        p2 = a(806 - long, -112 + dy * 1.25, -100 + .10 * dy * -1)
        limb(p0, p1, 13, 10, melt=8)
        limb(p1, p2, 9.5, 7.5, melt=4)
        limb(p2, p2 + (-36, dy * .14, -6), 8, 2.2, 1, melt=0)
    c.erode(3., .05, 2, 5)
    # Tip part 1 shares the hide's palette. Its raw ID also seeds its own noise.
    model.clay(c, {0: HIDE, 1: CLAWS}, finishes={1: HORN, 2: HORN, 3: Finish('Fur')}, paint_ids={2: 0, 3: 0})
    for s in (-1, 1):
        q, t = np.meshgrid(np.linspace(0, 1, 7), np.linspace(0, 2 * np.pi, 25))
        py, pz = np.cos(t) * q * 14.5, np.sin(t) * q * 8 * (1 - .35 * np.abs(np.cos(t)) ** 3)
        slit = np.exp(-(py / 2.6) ** 2)
        dye = mix(np.broadcast_to(linear(0xffa52a), (*q.shape, 3)), np.broadcast_to(linear(0xfff0a0), (*q.shape, 3)), np.clip(1.2 - 1.3 * q, 0, 1)) * (1 - .96 * slit[..., None])
        lean = s * .44
        at = np.stack([934 + 5 * q, y - 53 + s * 23 + py * np.cos(lean) - pz * np.sin(lean), z + 4 + py * np.sin(lean) + pz * np.cos(lean)], -1)
        props.sheet(model, at, dye=dye, glow=(2.2 * (1 - slit)).ravel(), wear=0, rough=1)


def slashed(model, rng, x, y, z, r, paint, *, planks=5, gone=(), hinge=1):
    """A round door that did not help."""
    outline = disc(y, z, r, 22)
    edges = np.linspace(-r, r, planks + 1)
    n = 0
    for a, b in zip(edges, edges[1:]):
        for piece in torn(clip(clip(outline, (1, 0), y + b - 1.3), (-1, 0), -(y + a + 1.3)), rng, 5.):
            n += 1
            if n not in gone:
                plate(model, piece, paint, rng, front=x + rng.uniform(-6, 3), deep=9, bevel=3., inset=0, low=z - r * 1.5, high=z + r, tilt=(rng.normal(0, .05), rng.normal(0, .05)), chips=int(rng.random() < .3))
    for h in (-.05, -.70):
        a = y + hinge * r * .52
        mason.block(model, (x - 7, a, z + h * r), (3.6, r * .32, 7), IRON, rng, wonky=(0, .05, .2), bevel=2.4, inset=0, chips=0, hide=((1, 0, 0),))
        for k in (-.6, .3):
            mason.rock(model, (x - 12, a + k * r * .3, z + h * r), (4.5, 5.5, 5.5), IRON, rng, cuts=4, bevel=1.4, spin=0)


def bundle(model, rng, at, wide, high, deep=26., spin=0.):
    """Wrapped in wax cloth and tied: whoever packed it meant to come back."""
    x, y, z = at
    first = len(model.parts['point'])
    mason.block(model, (x, y, z + high / 2), (deep, wide / 2, high / 2), WAX, rng, taper=.10, bevel=7, inset=6, chips=2, wonky=(.05, .07, .09), hide=((0, 0, -1),))
    for a in (-.2, .24):
        tube(model, rng, [(x - deep - 2, y + a * wide, z), (x - deep - 3, y + a * wide * .97, z + high * .5), (x - deep * .86, y + a * wide * .94, z + high + 1), (x + deep * .5, y + a * wide * .94, z + high + 2)], [2.8] * 3, ROPE, sides=6)
    tube(model, rng, [(x - deep - 2, y - wide * .52, z + high * .46), (x - deep - 5, y, z + high * .52), (x - deep - 2, y + wide * .52, z + high * .48)], [2.8] * 3, ROPE, sides=6)
    wheel(model, (x - deep - 5, y + .02 * wide, z + high * .52), [(9, -2, 0), (9, 3, 1), (6.5, 5, .3), (0, 5, 0)], Stuff(0x8c2f28, line=.3, vary=(2, .03, .03), finish=Finish('Bone')), rng, sides=11, wobble=.12)
    pose(model, first, (x, y, z), mason.turn(spin))


def dragged(hall, rng, lamps):
    """Layer 6. Something dragged a tunnel through the hill, and through two homes."""
    vault(hall, rng, lambda y: np.interp(y, [-1200, -760, -90, 60, 200, 300, 560, 660, 1200], [430, 540, 590, 560, 500, 540, 530, 440, 360]) + 12 * np.sin(y * .03), x=560)
    bank(hall, rng, -1240, -760, x=520, size=(100, 72))
    quarry(hall, rng, -770, -92, 0, 600, x=512, pipe=(-392, 264, 192))
    quarry(hall, rng, -96, 196, 0, 600, x=520, size=(104, 78))
    quarry(hall, rng, 636, 780, 0, 420, x=520)
    bank(hall, rng, 770, 1240, x=520, size=(100, 72))
    bank(hall, rng, 640, 790, 400, 640, x=530, size=(70, 60))
    for a, b, c in ((214, 352, 34), (208, 430, 40), (226, 492, 36), (640, 372, 40), (622, 446, 44), (596, 508, 40)):
        mason.rock(hall, (560 + rng.uniform(-20, 20), a, b), (44, c, c * 1.1), EARTH, rng, cuts=10, bevel=5, grain=0, hide=((1, 0, 0),))
    moved(hall, rng)
    for k in range(9):
        y = -600 + k * 47 + rng.uniform(-10, 10)
        mason.rock(hall, (446 + rng.uniform(-12, 20), y, 16 + 12 * (k % 2)), (34, rng.uniform(26, 44), rng.uniform(22, 40)), (EARTH, FRESH, EARTH)[k % 3], rng, cuts=9, bevel=5, grain=0)
    for a, b, size, spin in ((404, -262, 27, 20), (402, -560, 24, -30), (380, -520, 15, 10)):
        mason.block(hall, (a, b, size * .62), (size * .9, size * 1.15, size * .66), SLATE, rng, spin=(spin, 0, 8), chips=2, taper=.08, hide=((0, 0, -1),))
    # The homes.
    slit = lambda p: np.minimum.reduce([np.abs(p[..., 2] - claw(k, p[..., 1])[0]) - claw(k, p[..., 1])[1] for k in range(3)])
    home(hall, rng, 408, 452, 336, door=((-120, 92, 73), (112, 98, 78)), seed=23, stones=((-8, 262), (176, 190), (-196, 200)), tear=slit, coarse=1.12)
    ring(hall, rng, TRIM, 430, 288, 92, 74, 25, 44, 12, span=(-40, 220))
    ring(hall, rng, TRIM, 426, 520, 98, 79, 26, 46, 13, span=(-40, 220))
    slashed(hall, rng, 474, 288, 92, 71, Stuff(0x4c6f49, 0x446a50, vary=(5, .06, .05), line=.36, finish=Finish('Wood')), gone=(), hinge=-1)
    first = len(hall.parts['point'])
    slashed(hall, rng, 474, 520, 98, 76, Stuff(0x9a5a34, 0x87512f, vary=(5, .06, .05), line=.36, finish=Finish('Wood')), gone=(), hinge=1)
    pose(hall, first, (474, 594, 98), mason.turn(64, 0, 0) @ mason.turn(0, 0, 7), (8, -2, -4))
    ruin(hall, rng, 408)
    bundle(hall, rng, (430, 668, 0), 74, 52, spin=-10)
    bundle(hall, rng, (446, 654, 52), 54, 38, spin=14)
    bundle(hall, rng, (416, 738, 0), 48, 40, spin=22)
    stakes(hall, rng)
    tendrils(hall, rng, [([(470, 170, 660), (440, 262, 590), (426, 420, 560), (430, 560, 500), (440, 650, 420), (452, 700, 300)], 12),
                         ([(460, -60, 660), (440, -140, 590), (424, -230, 545), (426, -330, 528), (432, -420, 540)], 12)])
    lamps[0] = rig.key('warrens', .46, at=(320, 700, 600), aim=(-60, 0, 40), cone=(22, 46), color=SUN)
    fog = 0xa6ecd8
    lamps += [Lamp((806, -432, 470), fog, 80 * rig.BALL, 8, 'SPOT', aim=(.10, 0, -1), shape=(np.radians(96), .6), role='A'),
              rig.window('warrens', -400, 268, 200, 220, x=560, color=fog, shadow=True),
              rig.window('warrens', 420, 450, 300, 100, share=.3),
              Lamp((590, 418, 190), 0xffa850, 26 * rig.BALL, 12, role='F')]


def ruin(model, rng, y):
    """The room behind both doors. The lamp has fallen over and still burns."""
    plaster = Stuff(0x94724e, vary=(2, .01, .02), line=0, finish=Finish('Stone'))
    mason.block(model, (690, y, 140), (8, 196, 146), plaster, rng, chips=0, inset=0, grain=50, hide=((1, 0, 0),))
    for s in (-1, 1):
        mason.block(model, (610, y + s * 196, 140), (84, 8, 146), plaster, rng, chips=0, inset=0, grain=50, hide=())
    mason.block(model, (610, y, 284), (84, 200, 6), DARKOAK, rng, chips=0, inset=0, hide=())
    mason.block(model, (672, y + 6, 196), (14, 92, 4.5), OAK, rng, spin=(0, 0, -11), chips=0, inset=0, bevel=2)
    for k, r in ((-62, 12), (-34, 9)):
        pot(model, rng, (668, y + k, 200 - k * .19), r, r * 2.2, (CLAYPOT, FIELD)[k > -50])
    mason.block(model, (640, y + 104, 46), (36, 44, 5), OAK, rng, spin=(10, 0, 58), chips=1, inset=0, bevel=2.4, hide=())
    for a in (-128, -96):
        mason.block(model, (650, y + a, 34), (6, 6, 34), DARKOAK, rng, spin=(0, 0, 6), chips=0, inset=0, bevel=2, hide=())
    mason.block(model, (650, y - 112, 70), (28, 36, 5), OAK, rng, chips=0, inset=0, bevel=2.4, hide=())


def stakes(model, rng):
    """Stakes through the roots, with rags on them. It was not meant to come further than this."""
    tip = Stuff(TRIM.base, TRIM.odd, line=TRIM.line, finish=Finish('Wood'))
    for y, lean, high, rag in ((-656, .16, 176, 0x9a3a2c), (-612, -.10, 138, 0x8d7a5a), (-690, .30, 120, 0x8d7a5a)):
        x = 424 - .1 * abs(y + 650)
        top = np.array([x + 4, y + lean * high, high])
        tube(model, rng, [(x, y, -4), (x + 2, y + lean * high * .5, high * .5), top], [8, 7.5, 7], OAK, sides=7)
        mason.lathe(model, top, [(7.5, -3, 0), (6, 6, 0), (0, 24, 0)], tip, rng, sides=7, lean=(0, lean))
        for k, h in enumerate((.80, .72)):
            c = top * h + np.array([x, y, 0]) * (1 - h)
            ring_ = [(c[0] + np.cos(a) * 9.5, c[1] + np.sin(a) * 9.5, c[2] + 2 * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 9)]
            tube(model, rng, ring_, [3.4] * 3, Textile(rag, line=.1, fabric=Fabric('WashedLinen', axis='y')), sides=5)
        long = high * .30
        tail = np.array([(-7, 0), (7, 0), (11, -long * .7), (3, -long), (-6, -long * .8)])
        plate(model, tail + (c[1] + 4, c[2]), Textile(rag, vary=(2, .03, .03), line=.12, fabric=Fabric('WashedLinen')), rng, front=c[0] - 13, deep=5, bevel=2, inset=0, grain=0, tilt=(.1, .12))
    for a in range(5):
        y = -700 + a * 30
        tube(model, rng, [(438, y - 40, 2), (424, y - 10, 13 + 4 * (a % 2)), (412, y + 22, 9), (430, y + 60, 0)], [7, 9, 8, 4], BARK, sides=8)


SCAR = np.array([(-20, 100), (50, 134), (120, 158), (200, 172), (290, 172), (380, 148), (460, 108), (530, 60), (610, 8)], np.float64)


def scar(z):
    """Middle and half width of the wound in the wall."""
    return 392 + .10 * (z - 280), np.interp(z, *SCAR.T)


def chill(model, first, *, glow=.20, keep=.7):
    """What the mirror makes of things: the same shapes, and all of them cold. Only flames keep their color."""
    for dye, shine, wear in list(zip(model.parts['dye'], model.parts['glow'], model.parts['wear']))[first:]:
        warm = shine.reshape(-1, 1) > keep
        lum = np.clip((dye @ np.array([.3, .5, .2], np.float32)) / .22, 0, 1) ** .62
        cold = mix(np.broadcast_to(linear(0x07222e), dye.shape), np.broadcast_to(linear(0x4fb4ca), dye.shape), lum)
        dye[:] = np.where(warm, dye, cold)
        shine[:] = np.where(warm[:, 0], shine.reshape(-1), glow * (.35 + lum)).reshape(shine.shape)


def traveller(model, rng, at, high, *, pack=1., lamp=False):
    """A family that packed and never left. They stand on the other side of the glass."""
    x, y, z = at
    h = high
    cloth = Textile((0x6b5a48, 0x5b4a44, 0x73604a)[int(rng.integers(0, 3))], line=.2, vary=(3, .03, .05), fabric=Fabric('MilledWool', high / 176))
    mason.lathe(model, (x, y, z), [(h * .19, 0, 0), (h * .185, h * .10, 1), (h * .155, h * .40, 0), (h * .165, h * .62, 0), (h * .145, h * .74, 1), (h * .07, h * .81, 0)], cloth, rng, sides=16, flutes=6, deep=h * .012, wobble=.03)
    mason.lathe(model, (x + h * .01, y, z + h * .76), [(h * .085, 0, 0), (h * .105, h * .07, 0), (h * .098, h * .16, 0), (h * .06, h * .225, 0), (h * .012, h * .26, 1)], cloth, rng, sides=14, wobble=.03, lean=(.12, 0))
    plate(model, disc(y, z + h * .862, h * .062, 12, 1.2), Stuff(0x0c0a10, line=0, top=0), rng, front=x - h * .102, deep=8, bevel=1.5, inset=0, grain=0)
    for s in (-1, 1):
        tube(model, rng, [(x - 2, y + s * h * .13, z + h * .71), (x - h * .10, y + s * h * .21, z + h * .53), (x - h * .17, y + s * h * .15, z + h * (.42 + .05 * lamp * (s > 0)))], [h * .045, h * .045, h * .035], cloth, sides=7)
    if pack:
        mason.block(model, (x + h * .20, y, z + h * .62), (h * .10, h * .19 * pack, h * .19), Textile(0x8a7450, line=.3), rng, bevel=5, inset=0, chips=2, hide=())
        first = len(model.parts['point'])
        mason.lathe(model, (0, 0, 0), [(h * .05, -h * .25 * pack, 1), (h * .062, 0, 0), (h * .05, h * .25 * pack, 1), (0, h * .25 * pack, 0)], WAX.finished(Fabric('Canvas', .92, 1., axis='y')), rng, sides=10)
        pose(model, first, (0, 0, 0), mason.turn(0, 0, 90), (x + h * .20, y, z + h * .87))
    if lamp:
        lantern(model, rng, (x - h * .20, y + h * .15, z + h * .24), .8, z + h * .44)


def otherside(model, rng):
    """The same hall, once more. It is not quite the same."""
    first = len(model.parts['point'])
    for shape in mosaic(rng, (600, 90), (1250, 860), (100, 150), gap=6):
        plate(model, shape, FLAG, rng, front=-2, deep=14, axis=2, bevel=6, inset=0, grain=0)
    c = Clay((690, 130, -10), (960, 640, 700), 8.)
    for a, b, r in (((820, 250, -20), (842, 300, 260), 42), ((830, 312, -20), (850, 256, 250), 38)):
        root.limb(c, rng, [a, b, (846, 278 + (b[1] - 278) * -.7, 440), (850, 268 + (a[1] - 280) * 1.1, 690)], r, r * .74, 1000 * root.BARK, 14)
    for points, r in (([(830, 266, 90), (790, 214, 34), (770, 160, -6)], 25), ([(830, 306, 90), (790, 356, 32), (776, 412, -6)], 25), ([(820, 280, 80), (750, 276, 26), (716, 296, -6)], 22),
                      ([(846, 290, 400), (840, 372, 500), (850, 500, 570)], 23), ([(850, 380, 508), (850, 410, 580), (850, 420, 690)], 12), ([(846, 270, 440), (840, 200, 520), (850, 140, 640)], 20)):
        root.limb(c, rng, points, r, 8, 1000 * root.BARK, 12)
    model.clay(c, root.BARK_PAINTS)
    home(model, rng, 590, 250, 290, x=1030, door=(-34, 86, 72), windows=[(62, 128, 26)], seed=4, stones=(), coarse=1.9)
    ring(model, rng, TRIM, 970, 556, 86, 73, 23, 40, 12, span=(-30, 210))
    round_door(model, rng, 1010, 556, 86, 70, OAK)
    lit_window(model, rng, 1006, 652, 128, 25)
    lantern(model, rng, (950, 470, 176), 1., 226)
    chill(model, first)
    first = len(model.parts['point'])
    traveller(model, rng, (724, 412, 0), 176, lamp=True)
    traveller(model, rng, (760, 486, 0), 162, pack=1.2)
    traveller(model, rng, (712, 356, 0), 108, pack=0)
    chill(model, first, glow=.10)
    # Cold daylight, from a day that this place never had.
    y, z = np.meshgrid(np.linspace(60, 940, 34), np.linspace(-60, 760, 26))
    near = np.exp(-((y - 490) / 230) ** 2 - ((z - 210) / 290) ** 2)
    core = np.exp(-((y - 490) / 130) ** 2 - ((z - 190) / 190) ** 2)
    dye = mix(np.broadcast_to(linear(0x0b3444), (*y.shape, 3)), np.broadcast_to(linear(0x63cbe0), (*y.shape, 3)), np.clip(near * 1.1, 0, 1))
    dye = mix(dye, np.broadcast_to(linear(0xdcfbff), dye.shape), np.clip(core, 0, 1))
    props.sheet(model, np.stack([np.full_like(y, 1262.), y, z], -1), dye=dye, glow=1.15, wear=0, rough=1)


def shard(model, foot, way, r, long, stuff, rng, *, sides=6, tip=0xb8f2fa, base=.45, shine=(.04, .55), belly=.30, pale=.62):
    """A crystal with one clean point: a dark foot, and light that gathers in the tip."""
    way = np.asarray(way, np.float64) / np.linalg.norm(way)
    foot = np.asarray(foot, np.float64)
    u = np.cross(way, (.3, .9, .2) if abs(way[1]) < .8 else (.2, .1, .95))
    u /= np.linalg.norm(u)
    v = np.cross(way, u)
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False) + rng.uniform(0, 1) + rng.normal(0, .16, sides)
    q = r * rng.uniform(.80, 1.12, sides)
    out = u * np.cos(a)[:, None] + v * np.sin(a)[:, None]
    points = [foot + out * (q * .70)[:, None], foot + way * long * belly + out * q[:, None], foot + way * long * rng.uniform(.62, .74, sides)[:, None] + out * (q * .60)[:, None],
              (foot + way * long + (u * rng.uniform(-.2, .2) + v * rng.uniform(-.2, .2)) * r)[None]]
    mason.hull(model, np.vstack(points), stuff, rng, bevel=min(2.2, r * .11), inset=0, grain=max(10, r * .8), hide=(), low=foot[2] - 400, high=foot[2] + 400)
    p, dye, glow = (model.parts[k][-1] for k in ('point', 'dye', 'glow'))
    t = np.clip(((p - foot) @ way) / long, 0, 1)
    dye[:] = mix(dye * (base + (1 - base) * t)[:, None], np.broadcast_to(linear(tip), dye.shape), pale * t ** 2.2)
    glow[:] = (shine[0] + shine[1] * t ** 2.4).reshape(glow.shape)


def teeth(model, rng):
    """The glass has grown out of the wall, and it still grows."""
    for side in (-1, 1):
        z = -4.
        k = 0
        while z < 590:
            mid, half = scar(z)
            r = (rng.uniform(24, 33), rng.uniform(12, 17), rng.uniform(16, 22))[k % 3]
            long = r * rng.uniform(3.6, 4.8)
            up = np.interp(z, [0, 200, 400, 600], [.75, .25, -.15, -.8]) + rng.uniform(-.3, .3)
            shard(model, (536 - r * .4, mid + side * (half + r * 1.6), z), (-rng.uniform(.05, .5), -side, up), r, long, ICE, rng)
            if k % 3 != 1:
                # Others point away from it, into the room.
                q = r * rng.uniform(.45, .75)
                shard(model, (514, mid + side * (half + r * 1.9), z + rng.uniform(-16, 16)), (-.8, side * rng.uniform(.1, .9), up + rng.uniform(0, .6)), q, q * rng.uniform(3.2, 4.6), ICE, rng)
            z += r * rng.uniform(1.15, 1.5)
            k += 1
    for y, x, r, long, lean in ((276, 470, 23, 128, -.22), (246, 456, 13, 60, -.5), (310, 452, 13, 58, .12), (528, 462, 27, 158, .24), (562, 448, 15, 78, .5), (498, 446, 12, 54, -.12), (600, 470, 19, 104, .42), (636, 452, 11, 46, .6)):
        shard(model, (x, y, -8), (-.22, lean, 1), r, long, ICE, rng)


def cart(model, rng, at):
    """Everything they owned fits on two wheels."""
    x, y, z = at
    for k in range(4):
        mason.block(model, (x - 27 + 18 * k, y, z + 50), (8.2, 74, 4.5), OAK, rng, chips=0, bevel=2, inset=0, hide=())
    mason.block(model, (x - 38, y, z + 62), (4, 76, 9), OAK, rng, chips=1, bevel=2.4, inset=0, hide=())
    for s in (-1, 1):
        mason.block(model, (x - 38, y + s * 66, z + 68), (5, 5, 20), DARKOAK, rng, chips=0, bevel=2, inset=0, hide=())
    mason.block(model, (x - 24, y - 112, z + 44), (4, 50, 4), OAK, rng, spin=(0, 0, 9), chips=0, bevel=2, inset=0, hide=())
    wheel(model, (x - 46, y + 6, z + 36), [(35, -5, 0), (36, 0, 1), (35, 5, 1), (28, 5, 1), (28, -5, 0)], DARKOAK, rng, sides=20)
    wheel(model, (x - 46, y + 6, z + 36), [(8, -5, 0), (8, 8, 1), (5, 11, .4), (0, 11, 0)], IRON, rng, sides=10)
    for k in range(4):
        mason.block(model, (x - 46, y + 6, z + 36), (3, 3.4, 30), OAK, rng, spin=(0, 0, 45 * k + 12), chips=0, bevel=1.4, inset=0, hide=())
    crate(model, rng, (x, y - 34, z + 55), 25, 6)
    bundle(model, rng, (x - 6, y + 30, z + 55), 62, 40)
    bundle(model, rng, (x + 2, y + 12, z + 97), 58, 30, spin=9)
    pot(model, rng, (x - 4, y - 38, z + 106), 12, 28)
    # The bedding, rolled.
    first = len(model.parts['point'])
    mason.lathe(model, (0, 0, 0), [(0, -44, 0), (12, -44, 1), (14, 0, 0), (12, 44, 1), (0, 44, 0)], Textile(0x7d4038, 0x6d3a3a, vary=(2, .02, .03), line=.2, fabric=Fabric('MilledWool', axis='y')), rng, sides=11)
    pose(model, first, (0, 0, 0), mason.turn(0, 0, 90), (x - 20, y + 34, z + 142))


def mirrored(hall, rng, lamps):
    """Layer 7, the Mirror Scar. They packed to leave, and they never did: they are still in the glass."""
    vault(hall, rng, lambda y: np.interp(y, [-1200, -640, -560, -200, -60, 100, 240, 560, 1200], [330, 350, 500, 540, 520, 560, 600, 600, 400]) + 12 * np.sin(y * .029 + 2), x=566)
    bank(hall, rng, -1240, -600, x=536, size=(100, 72))
    for shape in mosaic(rng, (92, 0), (820, 620), (112, 84), gap=5., lost=0, stray=.95):
        m = shape.mean(0)
        mid, half = scar(m[1])
        side = 1 if m[0] > mid else -1
        slope = side * .10 + (np.interp(m[1] + 9, *SCAR.T) - np.interp(m[1] - 9, *SCAR.T)) / 18
        way = np.array([-side, slope])
        way = way / np.hypot(*way)
        shape = clip(shape, way, way @ (mid + side * half, m[1]))
        if len(shape) < 3 or area(shape) < 500:
            continue
        near = np.clip(1.5 - abs(m[0] - mid) / half, 0, 1)
        plate(hall, shape, FIELD if rng.random() < .2 else EARTH, rng, front=512 - rng.uniform(0, 24) - 26 * near, deep=80, tilt=(-side * .34 * near + rng.normal(0, .06), rng.normal(.02, .06)), bevel=6, inset=5, grain=30, chips=int(rng.random() < .6))
    bank(hall, rng, 800, 1240, x=520, size=(100, 72))
    for a, b in ((70, 196), (606, 860)):
        mason.block(hall, (588, (a + b) / 2, 320), (4, (b - a) / 2, 330), SOIL, rng, chips=0, bevel=0, inset=0)
    for a, b, c in ((-606, 330, 40), (-590, 400, 46), (-600, 474, 38), (-560, 520, 34)):
        mason.rock(hall, (566, a, b), (44, c, c), EARTH, rng, cuts=10, bevel=5, grain=0, hide=((1, 0, 0),))
    otherside(hall, rng)
    teeth(hall, rng)
    # The one home with a lamp.
    home(hall, rng, -412, 340, 316, door=(-46, 100, 86), windows=[(86, 150, 32)], seed=31, stones=((36, 40), (20, 236), (-136, 150)))
    ring(hall, rng, TRIM, 432, -458, 100, 87, 26, 44, 13, span=(-30, 210))
    round_door(hall, rng, 476, -458, 100, 84, Stuff(0x8a4a34, 0x7c4630, vary=(5, .05, .05), line=.34, finish=Finish('Wood')))
    mason.block(hall, (432, -458, 6), (28, 80, 8), TRIM, rng, chips=1)
    lit_window(hall, rng, 474, -326, 150, 31)
    chimney(hall, rng, (560, -350, 292), 74)
    lantern(hall, rng, (398, -388, 164), 1., 214)
    cart(hall, rng, (430, -626, 0))
    # The last stone of the archive. Nobody finished it.
    stele(hall, rng, -196, 84, 188, x=486, lean=.03, signs=[([(a, 128 + 6 * np.sin(a * .19)) for a in np.linspace(-25, 25, 9)], (3, 7, 6, 7, 3)), ([(a, 102 + 6 * np.sin(a * .19)) for a in np.linspace(-25, -2, 6)], (3, 7, 5, 2))], fade=140)
    for k in range(11):
        # Here stood the post of the Overseer. We build over its outline.
        if k in (3, 8):
            continue
        a = 2 * np.pi * (np.array([k + .04, k + .96]) + rng.normal(0, .03, 2)) / 11
        four = np.array([(170 + np.cos(b) * q, -395 + np.sin(b) * q) for b, q in ((a[0], 112), (a[0], 140), (a[1], 140), (a[1], 112))])
        plate(hall, four, FLAG, rng, front=2.4, deep=12, axis=2, bevel=3, inset=0, grain=16, chips=int(rng.random() < .4), light=1.35)
    tendrils(hall, rng, [([(460, -60, 660), (436, -150, 580), (424, -290, 548), (424, -420, 520), (430, -500, 440)], 12), ([(470, 170, 660), (440, 222, 590), (430, 236, 520), (440, 214, 440)], 11)])
    blue = 0x63cbe0
    lamps[0] = rig.key('warrens', .5, at=(780, -190, 590), aim=(-60, -80, 40), cone=(26, 48), color=SUN)
    lamps[1] = rig.card('warrens', 1.)
    lamps += [Lamp((600, 396, 300), blue, 34 * rig.PANE, 0, 'AREA', aim=(-1, -.12, -.2), shape=(400, 240), shadow=True, role='C'),
              Lamp((176, 56, 84), blue, 3.2 * rig.BALL, 14, role='C'),
              rig.torch('warrens', (346, -386, 176), .5), rig.window('warrens', -190, 380, 160, 260, share=.4)]


def spring(model, rng):
    """It has found its way up through the stones, and leaves through the floor."""
    a = np.linspace(0, 2 * np.pi, 25)
    q = np.linspace(0, 1, 7)
    aa, qq = np.meshgrid(a, q)
    y, x = 394 + np.cos(aa) * 40 * qq, 443 + np.sin(aa) * 15 * qq
    lip = np.exp(-((qq - .80) / .10) ** 2) * (.5 + .5 * np.sin(aa * 5 + 1))
    dye = mix(np.broadcast_to(linear(0x1f8a80), (*x.shape, 3)), np.broadcast_to(linear(0xc4fff0), (*x.shape, 3)), np.clip(lip + .8 * (1 - qq) ** 3, 0, 1))
    props.sheet(model, np.stack([x, y, 21 + 1.2 * np.sin(qq * 9)], -1), dye=dye, glow=.75, wear=0, finish=WATER, thick=1.)
    n = 11
    for i in range(n):
        t = 2 * np.pi * (i + .5) / n
        if -.99 < np.sin(t) < -.80:
            continue
        mason.rock(model, (443 + np.sin(t) * 19, 394 + np.cos(t) * 46, 18), (10, 13, 10), WET, rng, cuts=6, bevel=2.4)
    # Over the edge and into the crevasse.
    u, v = np.meshgrid(np.linspace(-1, 1, 11), np.linspace(0, 1, 16))
    fall = np.stack([430 - 22 * np.sin(np.clip(v * 2.2, 0, 1) * np.pi / 2), 394 + u * (15 - 3 * v) + 1.5 * np.sin(v * 9 + u * 3), 21 - 126 * np.clip(v - .12, 0, 1) ** 1.25], -1)
    lines = np.clip(np.sin(u * 7 + 2 * np.sin(v * 5)) * 1.4 - .3, 0, 1)
    dye = mix(np.broadcast_to(linear(0x2a9488), (*u.shape, 3)), np.broadcast_to(linear(0xd4fff4), (*u.shape, 3)), np.clip(lines + step(.85, 1, v), 0, 1))
    props.sheet(model, fall, dye=dye, glow=.55, wear=0, finish=WATER, thick=1.5)
    for k in range(7):
        button(model, rng, np.array([400 - rng.uniform(0, 22), 394 + (k - 3) * 9, -104 + rng.uniform(0, 4)]), np.array([0, 0, 1.]), rng.uniform(6, 11), 6, Stuff(0xbff4e6, glow=.35, line=0, warm=0), sides=8)


def pit(model, rng, at):
    """A fire pit, cold for years, and seven dolls around it."""
    x, y, z = at
    for i in range(9):
        t = 2 * np.pi * i / 9
        mason.rock(model, (x + np.sin(t) * 17, y + np.cos(t) * 27, z + 6), (9, 11, 9), FIELD, rng, cuts=7, bevel=2.5)
    for k in range(4):
        t = k * 1.7 + .4
        tube(model, rng, [(x + np.sin(t) * 12, y + np.cos(t) * 20, z + 4), (x - np.sin(t) * 3, y - np.cos(t) * 5, z + 15)], [4.4, 3.4], Stuff(0x2f2a2c, line=.3, finish=Finish('Wood')), sides=6)
    rags = (0xa8452f, 0x3d6a78, 0xc08a34, 0x7a5a78, 0x8f7f63)
    for i, t in enumerate(np.linspace(-.35, np.pi + .35, 7)):
        doll(model, rng, (x + np.sin(t) * 34, y - np.cos(t) * 66, z + 1), 44 + rng.uniform(-5, 7), np.arctan2(np.cos(t) * 66, -np.sin(t) * 34) + np.pi, rags[i % 5], fallen=i == 5)


def parlour(model, rng, y):
    """What the open door shows: a table for four, with one plate too many."""
    plaster = Stuff(0x8a6f52, vary=(2, .01, .02), line=0, finish=Finish('Stone'))
    mason.block(model, (688, y + 22, 104), (8, 104, 112), plaster, rng, chips=0, inset=0, grain=50, hide=((1, 0, 0),))
    for a in (-84, 128):
        mason.block(model, (604, y + a, 104), (88, 8, 112), plaster, rng, chips=0, inset=0, grain=50, hide=())
    mason.block(model, (604, y + 22, 214), (92, 112, 8), DARKOAK, rng, chips=0, inset=0, hide=())
    mason.block(model, (676, y + 22, 150), (13, 66, 4), OAK, rng, chips=0, inset=0, bevel=2)
    for k, r in ((-30, 10), (-4, 13), (30, 8), (56, 11)):
        pot(model, rng, (674, y + k, 154), r, r * 2.4, (CLAYPOT, FIELD)[k > 0])
    mason.block(model, (612, y + 40, 74), (34, 42, 5), OAK, rng, chips=0, inset=0, bevel=2.4, hide=())
    for a in (6, 74):
        mason.block(model, (606, y + a, 35), (6, 6, 35), DARKOAK, rng, chips=0, inset=0, bevel=2, hide=())
    pot(model, rng, (600, y + 52, 79), 8, 17)
    pot(model, rng, (606, y + 26, 79), 11, 8, DISH)


def build(layer):
    rng = np.random.default_rng(400 + layer)
    hall = Model(f'DeepHall{layer:02d}')
    ground(hall, rng)
    shell.well(hall, rng, TRIM, FIELD)
    fringe(hall, rng)
    lamps = [rig.key('warrens'), rig.card('warrens', 1.35)] + [rig.lantern('warrens', (66, y, 205)) for y in (-172, 172)]
    carve, distance = {4: (street, far), 5: (forest, far_forest), 6: (dragged, far_pipes), 7: (mirrored, far_dusk)}[layer]
    carve(hall, rng, lamps)
    away = distance(rng, layer)
    settle(hall)
    settle(away)
    return dict(hall=hall, far=away, lamps=lamps)

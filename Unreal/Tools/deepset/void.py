"""Layers 26 to 30. Nothing here is whole, and nothing falls: whatever was cut apart is held in place by light."""
import bmesh
import numpy as np

from fabrics import Fabric, Finish

from . import mason, noise, props, rig, root, shell
from .kit import Lamp, Model, linear, mix
from .mason import Stuff, Textile
from .reach import Frame, cut, emit, lantern, plate, portal, ribbon, sight, spun, stud, surround, tube, unit

STONE = Stuff(0x5d4e77, 0x4b426b, polished=.70, vary=(6, .03, .04), line=.72, top=.36, warm=.3, mottle=.07, finish=Finish('Stone'))  # What still stands,
SLAB = Stuff(0x40354f, 0x37304c, polished=.50, vary=(5, .03, .03), line=.85, top=.22, warm=.3, finish=Finish('Stone'))  # what people walk on,
TRIM = Stuff(0x8b7a9d, 0x786b90, polished=.62, vary=(4, .02, .04), line=.60, top=.30, warm=.3, finish=Finish('Stone'))  # what was once cut with care,
ROCK = Stuff(0x3a304d, 0x443752, vary=(6, .03, .04), line=.95, top=.42, warm=.3, finish=Finish('Rock'))  # and what lies under it.
SOIL = Stuff(0x150f1d, vary=(1, .01, .01), line=0, top=0, warm=0, finish=Finish('Soil'))
BONE = Stuff(0xc9bcd0, 0xb0a2bf, vary=(4, .02, .03), line=.4, warm=.5, finish=Finish('Bone'))
ISLE = Stuff(0x4c4457, 0x3d3648, vary=(5, .02, .04), line=.62, top=.5, warm=.2, finish=Finish('Rock'))
WOOD = Stuff(0x7a5236, 0x67503c, vary=(5, .05, .06), line=.45, warm=.6, finish=Finish('Wood'))
BEAM = Stuff(0x54382a, vary=(4, .04, .05), line=.5, warm=.6, finish=Finish('Wood'))
BRASS = Stuff(0xa9773a, vary=(2, .02, .03), line=.5, mottle=.03, finish=Finish('Bronze'))
IRON = Stuff(0x3c3f4b, line=.6, vary=(4, .02, .03), finish=Finish('Iron'))
NIGHT = 0x130b1b
ROSE = Stuff(0xffb2e8, glow=1.35, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
EMBER = Stuff(0xe58fd0, glow=.9, rough=1, line=0, top=0, vary=(3, .03, .04), mottle=0, wear=0, warm=0)
PLAIN = dict(rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)


# ── Cut stone ──────────────────────────────────────────────────────────────

def _hull(points):
    bm = bmesh.new()
    verts = [bm.verts.new(p) for p in np.asarray(points, np.float64)]
    made = bmesh.ops.convex_hull(bm, input=verts, use_existing_faces=False)
    inner = {v for v in (*made['geom_interior'], *made['geom_unused']) if isinstance(v, bmesh.types.BMVert) and v.is_valid and not v.link_faces}
    bmesh.ops.delete(bm, geom=list(inner), context='VERTS')
    bmesh.ops.dissolve_limit(bm, angle_limit=.10, verts=bm.verts[:], edges=bm.edges[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


def _finish(bm, model, stuff, rng, **how):
    """Finish a cut stone, and hold back every corner that a bevel has thrown out of it."""
    old = np.array([v.co for v in bm.verts], np.float64)
    bm.normal_update()
    ways = np.array([f.normal for f in bm.faces], np.float64)
    reach = np.array([max(f.normal.dot(v.co) for v in f.verts) for f in bm.faces])
    loose = 1. + .02 * np.ptp(old, axis=0).max()
    count = len(model.parts['point'])
    mason._finish(bm, model, stuff, rng, **how)
    for k in range(count, len(model.parts['point'])):
        p = model.parts['point'][k]
        out = np.flatnonzero((p @ ways.T - reach).max(1) > loose)
        for i in out:
            p[i] = old[np.argmin(((old - p[i]) ** 2).sum(1))]


def cleave(model, rng, points, planes, stuff, *, gap=12., drift=0., turned=0., aside=0., fill=ROSE, core=.72, bevel=5., inset=5., grain=34., light=1., hide=(), tone=None):
    """A stone that was cut in slices, each a hand's breadth from the next. Light stands in the cuts.

    Every plane is (a point, its normal), and the normals run from the first slice to the last."""
    points = np.asarray(points, np.float64)
    middle = points.mean(0)
    low, high = points[:, 2].min(), points[:, 2].max()
    tone = stuff.draw(rng) if tone is None else tone
    size = np.sort(np.ptp(points, axis=0))[0]
    planes = [(np.asarray(a, np.float64), unit(n)) for a, n in planes]
    for k in range(len(planes) + 1):
        bm = _hull(points)
        if k:
            at, way = planes[k - 1]
            mason._cut(bm, at + way * gap / 2, -way)
        if k < len(planes) and bm.faces:
            at, way = planes[k]
            mason._cut(bm, at - way * gap / 2, way)
        if len(bm.faces) < 4:
            bm.free()
            continue
        if drift or turned:
            c = np.mean([v.co for v in bm.verts], axis=0)
            R, move = mason.turn(*(rng.normal(0, turned, 3))), rng.normal(0, drift, 3) * (.4, 1, .3)
            move = move + np.array([0, aside * (1 if k % 2 else -.4), 0])
            for v in bm.verts:
                v.co = R @ (np.array(v.co) - c) + c + move
        _finish(bm, model, stuff, rng, bevel=min(bevel, .2 * size), inset=inset, grain=grain, hide=hide, order=0., tone=tone, low=low, high=high, soft=False, light=light)
    if fill is None:
        return
    for at, way in planes:
        c = middle + way * ((at - middle) @ way)
        bm = _hull((points - c) * core + c)
        mason._cut(bm, at + way * gap * .16, way)
        if bm.faces:
            mason._cut(bm, at - way * gap * .16, -way)
        if len(bm.faces) < 4:
            bm.free()
            continue
        _finish(bm, model, fill, rng, bevel=.6, inset=0, grain=0, hide=(), order=0., tone=None, low=low, high=high, soft=False, light=1.)


def pillar(model, rng, at, wide, deep, high, *, cuts=2, where=None, lean=(0., 0.), yaw=0., taper=.82, stuff=STONE, gap=13., tip=.5, **how):
    """A stone that stands, although it was cut through more than once."""
    x, y, z = at
    R = mason.turn(yaw)
    ring = np.array([(-1, -.62), (-.7, -1), (.8, -1), (1, .1), (.72, 1), (-.66, 1), (-1, .55)]) * (deep, wide)
    points = []
    for t, s in ((0, 1.), (.5, (1 + taper) / 2 + .03), (1., taper)):
        q = ring * s
        h = high * t + (q[:, 1] / wide * high * .075 * tip if t == 1. else 0)
        points.append(np.column_stack([q, np.broadcast_to(h, len(q))]))
    points = np.concatenate(points)
    points[:, 0] += lean[0] * points[:, 2]
    points[:, 1] += lean[1] * points[:, 2]
    points = points @ R.T + (x, y, z)
    planes = []
    for h in high * np.array([(k + 1 + rng.uniform(-.22, .22)) / (cuts + 1) for k in range(cuts)] if where is None else where):
        way = unit((rng.uniform(-.25, .1), rng.choice([-1, 1]) * rng.uniform(.12, .55), 1))
        planes.append(((x + lean[0] * h, y + lean[1] * h, z + h), way))
    cleave(model, rng, points, planes, stuff, gap=gap, drift=how.pop('drift', 2.4), turned=how.pop('turned', 1.), **how)


def island(model, rng, at, wide, high, *, stuff=ISLE, deep=.62, tilt=0., split=1, gap=None, light=1., caps=3, dust=5, fill=EMBER, grain=0., lit=1., turn=0.):
    """Ground that has come loose: flat above, a root of stone below."""
    start = len(model.parts['point'])
    f = Frame(at, roll=tilt)
    n = 7
    points = []
    for t, s, m in ((0, 1., n), (-.13, 1.03, n), (-.55, .60, 5), (-1., .10, 3)):
        a = np.linspace(0, 2 * np.pi, m, endpoint=False) + turn + .4 * t + rng.uniform(-.2, .2, m)
        q = s * rng.uniform(.88, 1.10, m)
        points.append(np.column_stack([np.cos(a) * q * wide * deep, np.sin(a) * q * wide + (-t) * wide * .10, np.full(m, t * high) + (rng.normal(0, high * .05, m) if t < 0 else 0)]))
    p = f(np.concatenate(points))
    planes = []
    for k in range(split):
        side = rng.uniform(-.45, .45) if split == 1 else -.4 + .8 * k / max(split - 1, 1)
        planes.append((f((0, side * wide, -high * .3)), f.way(unit((.1, 1, rng.uniform(-.5, .5))))))
    cleave(model, rng, p, planes, stuff, gap=gap or wide * .07, drift=wide * .012, fill=fill, bevel=min(6, wide * .045), inset=min(5, wide * .035), grain=grain, light=light, hide=((1, 0, 0),))
    # What was built on it.
    for _ in range(caps):
        q = rng.uniform(-.62, .62) * wide
        w = wide * rng.uniform(.14, .30)
        cut(model, f, (rng.uniform(-.3, .2) * wide * deep, q, wide * .02), (w * .8, w, wide * .035), stuff, rng, spin=(rng.uniform(-20, 20), 0, rng.normal(0, 3)), bevel=2.4, inset=2, grain=0, light=light * 1.15, hide=((0, 0, -1), (1, 0, 0)))
    for _ in range(dust):
        s = wide * rng.uniform(.03, .10)
        q = rng.uniform(-1.25, 1.25)
        mason.rock(model, f((rng.uniform(-.5, .5) * wide, q * wide, -high * rng.uniform(.1, 1.1) * (1.1 - .5 * abs(q)))), s, stuff, rng, cuts=7, grain=0, light=light)
    kindle(model, start, lit)


def kindle(model, start, power=1., *, above=(.66, .55, .74), below=(1.30, .34, .84), side=(.17, .12, .22), toward=0.):
    """No lamp of the hall reaches what floats behind it. It takes its light from the sky: pale from above, rose from below."""
    for k in range(start, len(model.parts['point'])):
        if model.parts['glow'][k].max() > .5:
            continue
        n = model.parts['normal'][k]
        up, down = np.clip(n[:, 2], 0, 1)[:, None], np.clip(-n[:, 2] * 1.15 + .10 * n[:, 1] * toward, 0, 1)[:, None]
        tint = np.asarray(side) + up * np.asarray(above) + down * np.asarray(below)
        model.parts['dye'][k] = (model.parts['dye'][k] * tint * 2.2).astype(np.float32)
        model.parts['glow'][k] = np.full(len(n), .5 * power, np.float32)


def belt(model, rng, x, line, count, *, span=(-2300, 2500), size=(26, 110), stuff=ISLE, tone=0x1d1027, middle=400., thick=50.):
    """What is left of the ground out there. Seen against the light it is only black."""
    dye = np.asarray(linear(tone))
    for k in range(count):
        y = span[0] + (span[1] - span[0]) * (k + rng.uniform(.1, .9)) / count
        w = rng.uniform(*size) * rng.uniform(.6, 1.1)
        z = line + rng.normal(0, thick * .5)
        n = 6
        a = np.linspace(0, 2 * np.pi, n, endpoint=False) + rng.uniform(0, 1)
        top = np.column_stack([np.cos(a) * w * .5, np.sin(a) * w * rng.uniform(.85, 1.1, n), rng.normal(0, w * .03, n)])
        low = np.column_stack([np.cos(a[::2]) * w * .2, np.sin(a[::2]) * w * .45, -w * rng.uniform(.25, .65, 3)])
        parts = [np.concatenate([top, low, [(0, rng.normal(0, .15) * w, -w * rng.uniform(.7, 1.2))]])]
        for _ in range(rng.integers(0, 4)):
            q, h, b = rng.uniform(-.6, .6) * w, w * rng.uniform(.2, .8), w * rng.uniform(.05, .13)
            t = rng.normal(0, .12) * h
            parts.append(np.array([(i * b, q + j * b + (t if m else 0), h * (1 + .12 * j) if m else -2) for i in (-1, 1) for j in (-1, 1) for m in (0, 1)]))
        for q in parts:
            bm = _hull(q + (x, y, z))
            _finish(bm, model, Stuff(tone, **PLAIN), rng, bevel=0, inset=0, grain=0, hide=((1, 0, 0),), order=0., tone=dye, low=0, high=1, soft=False, light=1.)
            up = np.clip(model.parts['normal'][-1][:, 2], 0, 1)[:, None]
            model.parts['dye'][-1] = np.broadcast_to(dye * (1 + 1.6 * up), model.parts['dye'][-1].shape).astype(np.float32)
            model.parts['glow'][-1][:] = 1.


def vein(model, rng, points, wide, *, jag=.13, up=(0, 0, 1), steps=5, power=1., bed=2.6, hot=0xffc4ee):
    """A crack with light in it, lying on a surface. It is widest near its first third, and its edges are deep rose."""
    points = np.asarray(points, np.float64)
    at = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))])
    t = np.linspace(0, 1, (len(points) - 1) * steps + 1)
    t[1:-1] += rng.uniform(-.3, .3, len(t) - 2) / len(t)
    line = np.stack([np.interp(t * at[-1], at, points[:, k]) for k in range(3)], 1)
    way = np.gradient(line, axis=0)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    up = np.asarray(up, np.float64)
    side = np.cross(way, up)
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
    line = line + side * (rng.normal(0, jag, len(t)) * wide * 1.6)[:, None]
    w = wide * np.clip(np.interp(t, [0, .3, 1], [.35, 1, .05]), .05, 1) * rng.uniform(.6, 1.2, len(t)) / 2
    m, i = len(t), np.arange(len(t) - 1)
    q = (-bed, -1, 1, bed)
    p = np.concatenate([line + side * (w * a)[:, None] + up * (.4 if abs(a) > 1 else 0) for a in q])
    dye = np.concatenate([np.broadcast_to(linear(c), (m, 3)) for c in (0x3a1238, hot, hot, 0x3a1238)])
    quads = np.concatenate([np.stack([i, i + 1, i + 1 + m, i + m], 1) + m * k for k in range(3)])
    emit(model, p, np.tile(up, (len(p), 1)), quads, ROSE, rng, dye=dye, glow=1.25 * power)


# ── The ground ─────────────────────────────────────────────────────────────

def ground(model, rng, rear, *, sides=880., chasm=True, glow=1., plates=None):
    """Paving that still lies where people need it and nowhere else. `rear` tells how far back it reaches at every Y."""
    cx, cy = root.path(0)

    def skip(x, y, d, w):
        if x + d > rear(y) + 8 or abs(y) + w * .5 > sides + 40 * np.sin(x * .021 + y):
            return True
        if x - d < 424 and abs(y - 416) < 62 + w:
            return True
        dx, dy = max(abs(x - 30) - d * .72, 0), max(abs(y) - w * .72, 0)
        return np.hypot(dx, dy) < 166 or (x - d * .6 < 30 and abs(y) - w * .72 < 164) or np.hypot(x - cx, y - cy) < 128
    if plates:
        plates()
    else:
        far = max(rear(y) for y in np.linspace(-sides, sides, 60))
        mason.paving(model, rng, SLAB, -268, far + 40, -1000, 1000, skip=skip, row=(80, 122))
        n = 11
        for i in range(n):
            a0, a1 = [np.pi * (k / n - .5) for k in (i, i + 1)]
            q0, q1 = 175, rng.uniform(204, 222)
            corners = [(30 + np.cos(a) * q, np.sin(a) * q, z) for q in (q0, q1) for a in (a0 + .011, a1 - .011) for z in (-20, rng.uniform(1.5, 5))]
            mason.hew(model, corners, SLAB, rng, hide=((0, 0, -1),), chips=int(rng.random() < .3), wonky=(.01, .01, .03), low=-34, high=6, grain=22)
        for side in (-1, 1):
            x = 27.
            while x > -264:
                w = min(rng.uniform(56, 96), x + 266)
                w = x + 266 if x - w < -236 else w
                wide = rng.uniform(15, 21)
                mason.block(model, (x - w / 2, side * (175 + wide), -8), (w / 2 - 1.8, wide, rng.uniform(10, 13)), SLAB, rng, hide=((0, 0, -1),), chips=int(rng.random() < .3), wonky=(.02, .02, .04), low=-34, high=6, grain=22)
                x -= w
        for _ in range(26):
            a, q = rng.uniform(0, 2 * np.pi), rng.uniform(112, 188)
            x, y = cx + np.cos(a) * q, cy + np.sin(a) * q
            if np.hypot(x - 30, y) > 196 and x < rear(y):
                mason.block(model, (x, y, rng.uniform(-9, 4)), (rng.uniform(18, 36), rng.uniform(18, 38), 10), SLAB, rng, spin=(rng.uniform(0, 90), rng.uniform(-14, 14), rng.uniform(-14, 14)), hide=((0, 0, -1),))
    # A dark bed keeps the joints shut. It ends before the paving does.
    for y0 in np.arange(-sides, sides - 1, 83):
        y = y0 + 41.5
        x1 = rear(y) - 62
        if abs(y) < 120:
            mason.block(model, ((190 + x1) / 2, y, -38), ((x1 - 190) / 2, 41, 11), SOIL, rng, chips=0, bevel=0, inset=0, grain=0)
        elif not 330 < y < 500:
            for a, b in ((-236, 98), (99, x1)):
                # In front, the bed stops behind the lining of the shaft.
                inner = max(abs(y) - 41, 150) if a < 0 else abs(y) - 41
                wide = (abs(y) + 41 - inner) / 2
                mason.block(model, ((a + b) / 2, np.sign(y) * (inner + wide), -38), ((b - a) / 2, wide, 11), SOIL, rng, chips=0, bevel=0, inset=0, grain=0)
    shell.well(model, rng, TRIM, STONE)
    if chasm:
        shell.crevasse(model, rng, SLAB, ROCK)
        # Down there it is not dark. A wide vein between the blocks would look like a torn rag.
        for k, (x, y) in enumerate(((-230, 420), (-40, 408), (150, 426))):
            vein(model, rng, [(x, y, -101), (x + 90, y + rng.uniform(-16, 16), -101), (x + 210, y + rng.uniform(-14, 14), -101)], 5, power=.5 * glow, hot=0xd070b0)
    # The cut in front. Its underside hangs in teeth of every length.
    for side in (-1, 1):
        y = side * 158.
        while abs(y) < sides:
            w = rng.uniform(70, 150)
            m = y + side * w / 2
            y += side * w
            if shell.CLEFT[0] - w * .3 < m < shell.CLEFT[1] + w * .3:
                continue
            long = rng.uniform(50, 150)
            mason.rock(model, (-242 + rng.uniform(-6, 10), m, -44), (32, w * .60, 34), ROCK, rng, cuts=8, lean=(-.5, .1, .1), spin=rng.uniform(-8, 8), hide=((1, 0, 0),))
            if long > 80:
                mason.rock(model, (-234, m + rng.uniform(-16, 16), -84), (28, w * .40, 34), ROCK, rng, cuts=8, lean=(-.4, 0, -.5), spin=rng.uniform(-9, 9), hide=((1, 0, 0),), light=.9)
            if long > 122:
                mason.rock(model, (-230, m + rng.uniform(-16, 16), -122), (20, w * .20, 34), ROCK, rng, cuts=7, lean=(-.3, 0, -.9), spin=rng.uniform(-9, 9), hide=((1, 0, 0),), light=.8)
    for y, w in ((-500, 340), (258, 98), (660, 175)):
        mason.block(model, (-196, y, -40), (8, w, 34), SOIL, rng, chips=0, bevel=0, inset=0, grain=0, wonky=(0, 0, 0))


def loose(model, rng, rear, count=16, *, span=(-800, 800), avoid=lambda y: False):
    """Paving that has let go and has not decided yet where to be."""
    for _ in range(count):
        y = rng.uniform(*span)
        t = rng.uniform(0, 1)
        if avoid(y):
            continue
        s = rng.uniform(16, 44) * (1.1 - .5 * t)
        cut(model, Frame((rear(y) + 26 + 150 * t, y, -8 + 46 * t * rng.uniform(-.8, 1.4)), yaw=rng.uniform(0, 90), pitch=rng.normal(0, 7 + 22 * t), roll=rng.normal(0, 7 + 22 * t)), (0, 0, 0), (s, s * rng.uniform(.7, 1.5), rng.uniform(7, 13)), SLAB, rng,
            chips=int(rng.random() < .6), bevel=4, inset=4)


def raft(model, rng, at, half, *, tilt=0., pitch=0., yaw=0.):
    """A piece of the floor on its own rock, a little apart from the rest."""
    f = Frame(at, yaw=yaw, pitch=pitch, roll=tilt)
    dx, dy = half
    rows, cols = max(1, int(round(dx / 52))), max(1, int(round(dy / 62)))
    for i in range(rows):
        for k in range(cols):
            w, d = dy / cols, dx / rows
            if rng.random() < .10 and rows * cols > 3:
                continue
            cut(model, f, (-dx + d * (2 * i + 1), -dy + w * (2 * k + 1), -12 + rng.normal(0, 1.4)), (d - 2.2, w - 2.2, 12), SLAB, rng, chips=int(rng.random() < .35), spin=(rng.normal(0, 1), 0, 0), hide=((0, 0, -1),))
    a = np.linspace(0, 2 * np.pi, 10, endpoint=False)
    points = np.concatenate([np.column_stack([np.cos(a) * dx * s * rng.uniform(.85, 1.05, 10), np.sin(a) * dy * s * rng.uniform(.85, 1.05, 10), np.full(10, z)]) for z, s in ((-22, 1.), (-52, .86), (-104, .46), (-142, .12))])
    cleave(model, rng, f(points), [(f((0, rng.uniform(-.3, .3) * dy, -60)), f.way(unit((.1, 1, rng.uniform(-.4, .4)))))], ROCK, gap=9, drift=1.5, fill=EMBER, hide=((0, 0, 1), (1, 0, 0)), grain=40)


def fringe(model, rng):
    """What hangs into the picture from above. Here it hangs from nothing."""
    for y, s in ((-930, 1.2), (-660, .8), (-540, .5), (585, .6), (720, 1.), (960, 1.3)):
        mason.rock(model, (-250, y + rng.uniform(-14, 14), 634 + 10 * s), (26, 46 * s, 34 * s), ROCK, rng, cuts=9, lean=(0, 0, -.5), hide=((1, 0, 0),), light=.5)
    for _ in range(9):
        y = rng.choice([-1, 1]) * rng.uniform(470, 900)
        mason.rock(model, (-262 + rng.uniform(-12, 12), y, rng.uniform(540, 606)), rng.uniform(5, 13), ROCK, rng, cuts=7, grain=0, light=.5)


# ── What is behind it ──────────────────────────────────────────────────────

def night(model, rng, *, rift=0., line=-60., middle=400., wide=900., stars=260, halo=0x5c2857, near=(), under=150.):
    """No wall and no sky. All halls of the Void share one darkness, so that nobody sees where one of them ends."""
    y, z = np.meshgrid(np.linspace(-3000, 3200, 12), np.linspace(-1250, 1250, 8))
    props.sheet(model, np.stack([np.full_like(y, 2600.), y, z], -1), dye=np.broadcast_to(linear(NIGHT), (*y.shape, 3)), glow=1., wear=0, rough=1)

    def sky(y, z):
        """The color of the darkness at a point of the sheet behind the light."""
        if not rift:
            return np.broadcast_to(linear(NIGHT), (*np.shape(y), 3))
        d = z - line
        t = np.where(d > 0, np.exp(-np.abs(d) / 105.), np.exp(-np.abs(d) / 42.)) * (.22 + .78 * np.exp(-((y - middle) / wide) ** 2))
        t = t * (1 + .35 * noise.value(np.stack([np.ravel(y) * .006, np.ravel(z) * .004, 0 * np.ravel(y)], 1), 3).reshape(np.shape(y)))
        t = np.clip(t * np.clip(np.minimum((d + under) / 60, (600 - d) / 130), 0, 1) * rift, 0, 1)[..., None]
        c = linear(NIGHT) * (1 - t) + np.asarray(linear(halo)) * t * 1.7
        for y1, z1, wide_, tall, color, power in near:
            q = np.exp(-np.hypot((y - y1) / wide_, (z - z1) / tall) ** 1.3) * power * np.clip(np.minimum((d + under) / 60, (600 - d) / 130), 0, 1)
            c = c + np.asarray(linear(color)) * q[..., None]
        return c
    if rift:
        # Light rises from a crack in it and gets nowhere.
        y, z = np.meshgrid(np.linspace(-2500, 2700, 120), np.linspace(line - under, line + 600, 56))
        props.sheet(model, np.stack([np.full_like(y, 2590.), y, z], -1), dye=sky(y, z), glow=1., wear=0, rough=1)
        y = -2300.
        while y < 2500:
            long = rng.uniform(60, 420)
            m = max(4, int(long / 45))
            x = np.linspace(y, y + long, m)
            q = np.exp(-((x - middle) / wide) ** 2) * .9 + .1
            w = 9 * rift * q * np.sin(np.linspace(0, np.pi, m)) * rng.uniform(.5, 1.3, m) + .3
            c = line + rng.normal(0, 13) + np.cumsum(rng.normal(0, 6, m))
            p = np.concatenate([np.column_stack([np.full(m, 2580.), x, c + w]), np.column_stack([np.full(m, 2580.), x, c - w])])
            i = np.arange(m - 1)
            emit(model, p, np.tile((-1., 0, 0), (2 * m, 1)), np.stack([i, i + 1, i + m + 1, i + m], 1), Stuff(0xd678b4, glow=.95, **PLAIN), rng)
            y += long * rng.uniform(.7, 1.1)
        belt(model, rng, 2480, line - 14, 30, tone=0x25122e)
        belt(model, rng, 2300, line - 36, 13, size=(50, 150), tone=0x120a19, thick=80)
    # Stars, if that is what they are. Most are faint.
    n = stars
    at = np.column_stack([np.full(n, 2575.), rng.uniform(-2300, 2500, n), rng.uniform(-420, 400, n)])
    # Many of them keep to one road across the dark.
    road = rng.random(n) < .55
    at[road, 2] = np.clip(120 + .16 * (at[road, 1] - 200) + rng.normal(0, 48, road.sum()), -420, 400)
    s = rng.choice([1.7, 2.4, 3.4], n, p=[.6, .3, .1])
    p = np.concatenate([at + np.column_stack([0 * s, a * s, b * s]) for a, b in ((-1, 0), (0, -1.5), (1, 0), (0, 1.5))])
    i = np.arange(n)
    tone = np.asarray(linear(0xf2dcff))[None] * rng.uniform(.18, 1., n)[:, None]
    emit(model, p, np.tile((-1., 0, 0), (4 * n, 1)), np.stack([i, i + n, i + 2 * n, i + 3 * n], 1), ROSE, rng, dye=np.tile(tone, (4, 1)), glow=1.2)
    return sky


def eclipse(model, sky, x, y, z, r, *, rim=0xffe3fa, thin=.018):
    """A black disc. Its edge is thinner than a hair and brighter than anything else."""
    a = np.linspace(0, 2 * np.pi, 73)
    q = np.array([0., .55, 1.])
    p = np.stack([np.full((3, 73), x), y + np.outer(q, np.cos(a)) * r, z + np.outer(q, np.sin(a)) * r], -1)
    props.sheet(model, p, dye=np.broadcast_to(linear(0x050308), (3, 73, 3)), glow=0, wear=0, rough=1)
    w = r * thin * (1 + 1.6 * np.clip(np.cos(a - 2.2), 0, 1) ** 3)
    p = np.stack([np.stack([np.full(73, x + 3.), y + np.cos(a) * (r + k * w), z + np.sin(a) * (r + k * w)], -1) for k in (-.4, 1)])
    props.sheet(model, p, dye=np.broadcast_to(linear(rim), (2, 73, 3)), glow=2.2, wear=0, rough=1)
    q = np.linspace(1., 1.55, 9)
    p = np.stack([np.full((9, 73), x + 8.), y + np.outer(q, np.cos(a)) * r, z + np.outer(q, np.sin(a)) * r], -1)
    t = (np.clip(1 - (q - 1) / .55, 0, 1) ** 2.6)[:, None, None] * .5
    s = (2590. + 2603) / (x + 8. + 2603)
    behind = sky(50 + (p[..., 1] - 50) * s, 707 + (p[..., 2] - 707) * s)
    props.sheet(model, p, dye=behind * (1 - t) + np.asarray(linear(0x8a4685)) * t, glow=1., wear=0, rough=1)


# ── Layer 26: what the crates stand on ─────────────────────────────────────

def crate(model, rng, f, s, *, mark=False, lid=True):
    """Ours, from the camp: planks in a frame, with iron at the corners."""
    n = 4
    post, front, side = (BEAM.along(f.way(axis)) for axis in ((0, 0, 1), (0, 1, 0), (1, 0, 0)))
    for k in range(n):
        w = 2 * s / n
        cut(model, f, (0, -s + w * (k + .5), s), (s * .93, w / 2 - .5, s * .95), WOOD, rng, bevel=1.4, inset=0, grain=0, hide=((0, 0, -1), (1, 0, 0)), wonky=(0, 0, .02))
    for h in (.14, 1.86):
        cut(model, f, (-s * .96, 0, s * h), (s * .09, s, s * .14), front, rng, bevel=1.6, inset=0, grain=0)
        for q in (-1, 1):
            cut(model, f, (0, q * s * .96, s * h), (s, s * .09, s * .14), side, rng, bevel=1.6, inset=0, grain=0)
    for q in (-1, 1):
        cut(model, f, (-s * .98, q * s * .86, s), (s * .10, s * .14, s * .99), post, rng, bevel=1.6, inset=0, grain=0)
        for h in (.14, 1.86):
            cut(model, f, (-s * 1.06, q * s * .86, s * h), (s * .06, s * .17, s * .17), IRON, rng, bevel=1.2, inset=0, grain=0)
    long = np.hypot(1.44, 1.44) * s
    spin = (0, 0, 45 * rng.choice([-1, 1]))
    brace = BEAM.along(f.way(mason.turn(*spin)[:, 1]))
    cut(model, f, (-s * .99, 0, s), (s * .07, long * .5, s * .12), brace, rng, spin=spin, bevel=1.4, inset=0, grain=0)
    if mark:
        q = np.array([(0, .52), (.42, 0), (0, -.52), (-.42, 0)]) * s
        plate(model, q, BRASS, rng, frame=f.then((-s * 1.14, 0, s)), deep=4, bevel=1.4, band=1.4, split=0)


def certainty(model, rng, f, s, *, power=1.):
    """The floor of one crate. It is there because somebody is sure of it."""
    u, v = np.meshgrid(np.linspace(-1, 1, 21), np.linspace(-1, 1, 21))
    r = np.maximum(np.abs(u), np.abs(v))
    t = np.clip((1 - r) / .36, 0, 1) ** 1.3 * np.where(r > .955, 0, 1) + np.where((r > .92) & (r < .97), .40, 0)
    at = f(np.stack([u * s, v * s, 0 * u - 2.5], -1).reshape(-1, 3)).reshape(21, 21, 3)
    dye = np.asarray(linear(NIGHT))[None, None] * (1 - t[..., None]) + np.asarray(linear(0xffb9e8))[None, None] * t[..., None]
    n = f.way((0, 0, 1))
    i = np.arange(441).reshape(21, 21)
    quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 4)
    keep = r.ravel()[quads].min(1) < .97
    emit(model, at.reshape(-1, 3), np.tile(n, (441, 1)), quads[keep], ROSE, rng, dye=dye.reshape(-1, 3), glow=1.35 * power)
    emit(model, at.reshape(-1, 3) - n * 1.2, np.tile(-n, (441, 1)), quads[keep], ROSE, rng, dye=dye.reshape(-1, 3), glow=1.0 * power)


def three_islands(rng):
    made = Model('DeepFar26')
    sky = night(made, rng, rift=.6, line=-70, middle=700, wide=800)
    y, z = sight(478, 372, 2450)
    eclipse(made, sky, 2450, y, z, 112)
    for y0, z0, x, w, h, tilt in ((330, 200, 1050, 150, 175, -3), (505, 268, 1700, 120, 140, 4), (296, 352, 2250, 84, 100, 2)):
        y, z = sight(y0, z0, x)
        island(made, rng, (x, y, z), w, h, tilt=tilt, split=2 if w > 130 else 1)
        start = len(made.parts['point'])
        for k in range(3 if w > 130 else 2):
            pillar(made, rng, (x + rng.uniform(-20, 30), y + (k - 1) * w * .42, z - 2), w * .10, w * .08, w * (.42, .85, .6)[k], cuts=1, stuff=ISLE, gap=w * .05, fill=EMBER, grain=0, bevel=2, inset=0, lean=(0, rng.uniform(-.12, .12)))
        kindle(made, start, 1.)
    # The stair turns and goes on. Somebody has always been here before.
    y0, z0, s = -214., 428., 26.
    for k in range(9):
        x = 760 + 72 * k
        t = (x + 2603) / (533 + 2603)
        y, z = sight(y0, z0, x)
        f = Frame((x, y, z), yaw=rng.uniform(-14, 14))
        start = len(made.parts['point'])
        crate(made, rng, f, s) if k < 4 else cut(made, f, (0, 0, s), (s, s, s), WOOD, rng, bevel=2.5, inset=4, grain=0)
        kindle(made, start, .8, side=(.30, .21, .27), above=(.5, .4, .5))
        certainty(made, rng, f, s * 1.5, power=.9)
        y0 -= 1.92 * s / t
        z0 += .80 * s / t
        s *= .90
    for y0, z0, x, w in ((-900, 260, 1300, 130), (-1050, 380, 2000, 110), (820, 330, 1400, 110), (1010, 220, 1900, 150), (-440, 205, 2100, 80)):
        y, z = sight(y0, z0, x)
        island(made, rng, (x, y, z), w, w * 1.1, tilt=rng.uniform(-5, 5))
    return made


def layer26(rng):
    hall = Model('DeepHall26')
    rear = lambda y: 424 + 20 * np.sin(y * .013) + 14 * np.sin(y * .041 + 1)
    ground(hall, rng, rear)
    loose(hall, rng, rear, 15, avoid=lambda y: -120 < y < 200)
    # The stair that is not there: crate after crate, each on its own piece of certainty.
    s = 28.
    for k in range(8):
        x, y, z = 440 + 12 * k, -548 + 51 * k, 2 + 47 * k
        f = Frame((x, y, z), yaw=(-7, 5, -3, 9, -6, 3, -9, 6)[k])
        if k:
            certainty(hall, rng, f, s * 1.62)
        crate(hall, rng, f, s, mark=k in (1, 5))
    lantern(hall, rng, (440 + 36 - 6, -548 + 153 - 4, 2 + 141 + 2 * s + 18), 1., hook=0)
    crate(hall, rng, Frame((452, -616, 0), yaw=16), 30, mark=True)
    crate(hall, rng, Frame((392, -590, 0), yaw=-22), 23)
    crate(hall, rng, Frame((456, -612, 60), yaw=-9), 22)
    # On the right, stones that stand and do not know why.
    pillar(hall, rng, (392, 610, 0), 44, 34, 330, cuts=3, lean=(0, .06), aside=9)
    pillar(hall, rng, (430, 706, 0), 34, 28, 212, cuts=2, lean=(0, -.09))
    pillar(hall, rng, (380, -716, 0), 40, 32, 286, cuts=2, lean=(0, -.07), aside=11)
    for y, tilt, z in ((-985, 4, -14), (985, -5, 10)):
        raft(hall, rng, (150, y, z), (250, 112), tilt=tilt)
    pillar(hall, rng, (300, -980, -8), 52, 38, 396, cuts=3, lean=(0, .04))
    pillar(hall, rng, (290, 965, 10), 46, 36, 300, cuts=2, lean=(0, -.08))
    fringe(hall, rng)
    return hall, three_islands(rng)


# ── Layer 27: a door that was left unlocked ────────────────────────────────

def _soft(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def morning(model, x, y0, half, spring, *, foot=6., power=1., step=1.3):
    """What lies behind the door: a hill, a path and a morning. Nobody has seen one since the first stair."""
    top = spring + half
    u, v = np.meshgrid(np.arange(-half - 3, half + 3.1, step), np.arange(foot - 3, top + 3.1, step), indexing='ij')
    y, z = u.ravel(), v.ravel()
    n = len(y)
    c, glow = np.zeros((n, 3)), np.full(n, .8)
    rng = np.random.default_rng(27)

    def brush(sy, sz, octaves=3, seed=1):
        return noise.fbm(np.stack([y * sy, z * sz, 0 * y + seed * 1.7], 1).astype(np.float32), octaves, seed)
    rough = 1.6 * brush(.16, .22, 2, 21) + .8 * brush(.45, .5, 2, 22)

    def lay(shape, tone, light=None):
        """One cut shape on top of the others: `shape` is the distance to its edge, positive inside."""
        nonlocal c, glow
        t = np.clip((shape + rough) / (1.5 * step) + .5, 0, 1)
        tone = np.asarray(linear(tone)) if isinstance(tone, int) else tone
        c = c * (1 - t[:, None]) + tone * t[:, None]
        if light is not None:
            glow = glow * (1 - t) + light * t

    def tones(t, *colors):
        """Flat tones with hard borders, like planes of a cut stone."""
        t = np.clip(t, 0, .999) * len(colors)
        k = t.astype(int)
        soft = np.clip((t - k - .88) / .12, 0, 1)[:, None]
        palette = np.stack([linear(q) for q in colors])
        return palette[k] * (1 - soft) + palette[np.minimum(k + 1, len(colors) - 1)] * soft
    h = z / top
    c = mix(mix(np.tile(linear(0xffd488), (n, 1)), np.tile(linear(0xb4d8d0), (n, 1)), _soft(.36, .68, h)), np.tile(linear(0x2f86c4), (n, 1)), _soft(.62, 1.02, h))
    sy, sz = half * .46, top * .60
    d = np.hypot(y - sy, z - sz)
    c = mix(c, np.tile(linear(0xfff0b8), (n, 1)), np.clip(.75 * np.exp(-d / 20), 0, 1))
    glow = .72 + .5 * np.exp(-d / 24)
    lay(11.5 - d, 0xfff6c8, 1.8)
    for cy, cz, w in ((-.42, .80, 26), (.45, .885, 21), (.02, .70, 13)):
        cy, cz = cy * half, cz * top
        body = np.max([r * w - np.hypot(y - cy - q * w, (z - cz - e * w) * 1.15) for q, e, r in ((-.75, .02, .32), (-.3, .18, .46), (.25, .12, .42), (.72, .0, .28))], 0)
        lay(np.minimum(body, z - cz + .16 * w), 0xc9d9ea)
        lay(np.minimum(body - .06 * w, z - cz - .10 * w - .10 * (sy - y) * .3), 0xfffaf0)

    def peak(at, high, wide, dark, light):
        line = high - np.abs(y - at) * high / wide * .62 + 2.4 * noise.value(np.stack([y * .16, 0 * y, 0 * y + at], 1).astype(np.float32), 3)
        crest = at + 5 * noise.value(np.stack([z * .10, 0 * y, 0 * y + at], 1).astype(np.float32), 5) - (high - z) * .16
        lay(line - z, dark, .74)
        lay(np.minimum(line - z, y - crest), light, .86)
        snow = high * .84 + 4 * noise.value(np.stack([y * .3, 0 * y, 0 * y + at], 1).astype(np.float32), 7)
        lay(np.minimum(line - z, z - snow), 0xe8eef6)
    peak(-half * .55, top * .60, 84, 0x5d7fb4, 0x9cb4d4)
    peak(half * .12, top * .50, 66, 0x6d8fbc, 0xb4c6dc)
    peak(half * .92, top * .55, 70, 0x6787b8, 0xa8bed8)
    lay(top * .395 + 8 * np.sin(y * .04 + 2.6) - z, tones(.45 + .4 * np.sin(y * .04 + 1.2) + (z - top * .36) * .02, 0x4b8c78, 0x68a680, 0x8fc088), .74)
    brow = top * .30 + 15 * np.cos((y - half * .15) / half * 1.35)
    # A roof and a tree on the brow.
    hy, hz = half * .36, top * .30 + 11
    lay(np.minimum(10 - np.abs(y - hy), np.minimum(z - hz + 9, hz + 14 - z)), 0xd8b690)
    lay(np.minimum(np.minimum(hy + 10 - y, y - hy + 3), np.minimum(z - hz + 9, hz + 14 - z)), 0xfff0d0, .95)
    lay(np.minimum(np.minimum(3 - np.abs(y - hy - 8), z - hz - 12), hz + 30 - z), 0x8c4438)
    lay(np.minimum(z - hz - 12, 17 - np.abs(y - hy) - (z - hz - 12) * .78), 0xd4604a, .85)
    lay(np.minimum(np.minimum(z - hz - 12, 17 - np.abs(y - hy) - (z - hz - 12) * .78), hy - 3 - y), 0xa8443c, .75)
    lay(np.minimum(2.6 - np.abs(y - hy - 4), 3.4 - np.abs(z - hz - 3)), 0x6a4a3c)
    ty, tz = -half * .44, top * .30 + 6
    lay(np.minimum(2.7 - np.abs(y - ty - .06 * (z - tz)), np.minimum(z - tz + 6, tz + 38 - z)), 0x6b4630)
    crown = [(0, 50, 19), (-13, 41, 14), (13, 43, 14), (4, 63, 13), (-9, 58, 12)]
    for shrink, move, tone in ((0, 0, 0x2a5c38), (.18, 2.4, 0x437f3e), (.38, 4.8, 0x74a644), (.62, 7., 0xb8cc58)):
        lay(np.max([r * (1 - shrink) - np.hypot(y - ty - q - move, z - tz - e - move) for q, e, r in crown], 0), tone, .78)
    lay(brow - z, tones(.52 + .34 * np.sin((y - half * .15) / half * 1.35) + .62 * brush(.035, .11, 4, 9) + (z - brow) * .0060, 0x245c3a, 0x3a7c3e, 0x5f9c40, 0x90b848, 0xc4d060), .74)
    t = np.clip((z - foot) / (brow - foot), 0, 1)
    middle = half * (.02 + .34 * t) + 17 * np.sin(t * 5.4) * (.35 + .65 * t)
    wide = 27 * (1 - t) ** 1.4 + 2.2
    lay(np.minimum(wide - np.abs(y - middle), brow - z), 0xb08050, .8)
    lay(np.minimum(wide * .86 - np.abs(y - middle - wide * .06), brow - z), 0xf0d49a, .9)
    c = c * (1 + .30 * brush(.09, .14, 3, 31) + .14 * brush(.4, .6, 2, 32))[:, None]
    for _ in range(46):
        far = rng.uniform(0, 1) ** .8
        q, e = rng.uniform(-half, half), foot + (top * .26 - foot) * far
        r = 3.0 * (1 - .66 * far)
        lay(np.where(np.abs(y - middle) < wide + 2, -9, r - np.hypot(y - q, (z - e) * 1.2)), int(rng.choice([0xfffaf0, 0xffcc58, 0xf07c6c])), .95)
    q = np.where(z > spring, np.hypot(y, z - spring), np.abs(y))
    index = np.arange(n).reshape(u.shape)
    quads = np.stack([index[:-1, :-1], index[:-1, 1:], index[1:, 1:], index[1:, :-1]], -1).reshape(-1, 4)
    keep = q[quads].min(1) < half + 2
    used, back = np.unique(quads[keep], return_inverse=True)
    emit(model, np.column_stack([np.full(n, x), y0 + y, z])[used], np.tile((-1., 0, 0), (len(used), 1)), back.reshape(-1, 4), ROSE, rng, dye=np.clip(c, 0, 1)[used], glow=(glow * power)[used])


def leaf(model, rng, hinge, wide, spring, *, turned=164., planks=4):
    """The door itself, folded back against its frame. It is made for somebody of our size."""
    # Turned this far, its inner side (x) looks at us.
    f = Frame(hinge, yaw=turned)
    w = wide / planks
    for k in range(planks):
        m = w * (k + .5)
        # Closed, the leaf filled the arch: its outer side is the round one.
        high = spring + np.sqrt(max((wide / 2) ** 2 - (m - wide / 2) ** 2, 0)) * .98
        cut(model, f, (0, m, high / 2 + 6), (5, w / 2 - 1.3, high / 2), WOOD, rng, bevel=2.2, inset=2.4, grain=0, wonky=(0, 0, .01), light=rng.uniform(.9, 1.15))
    for h in (.16, .52, .86):
        cut(model, f, (6.5, wide * .48, spring * h + 14), (2.6, wide * .46, 9), IRON, rng, bevel=1.4, inset=0, grain=0)
        for k in range(planks):
            stud(model, f((10, w * (k + .5), spring * h + 14)), 4.2, BRASS, rng)
    spun(model, f((9, wide * .86, spring * .42)), f.way((1, 0, 0)), [(9, 0, 0), (9, 3, 1), (4, 4, 0), (4, 7, 0), (0, 8, 1)], BRASS, rng, sides=12)


def frame(model, rng, at, half, high, *, band=30., deep=24., tilt=0., yaw=0., cuts=(2, 1), stuff=STONE, gap=11., fill=ROSE, gone=False, **how):
    """Three stones and nothing between them. Somebody wanted a door here."""
    f = Frame(at, yaw=yaw, roll=tilt)

    def bar(middle, size, planes):
        p = np.array([(i, j, k) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)], np.float64) * size
        cleave(model, rng, f(p * (1 + rng.uniform(-.05, .05, (8, 3))) + middle), [(f(a), f.way(unit(n))) for a, n in planes], stuff, gap=gap, fill=fill, **how)
    for k, side in enumerate((-1, 1)):
        planes = []
        for i in range(cuts[k]):
            h = high * (i + 1 + rng.uniform(-.2, .2)) / (cuts[k] + 1)
            planes.append(((0, side * (half + band / 2), h), (rng.uniform(-.2, .1), rng.choice([-1, 1]) * rng.uniform(.2, .6), 1)))
        bar((0, side * (half + band / 2), high / 2), (deep, band / 2, high / 2), planes)
    if not gone:
        q = rng.uniform(-.4, .4) * half
        bar((0, 0, high + band * .5 + 5), (deep * 1.12, half + band * 1.25, band * .46), [((0, q, high + band / 2), (0, 1, rng.uniform(-.5, .5)))])


def tuft(model, rng, at, size, count=6, *, flower=0):
    """Grass has come through the door with the light."""
    for k in range(count):
        lean = rng.uniform(-.7, .7)
        long = size * rng.uniform(.6, 1.1)
        t = np.linspace(0, 1, 5)
        foot = np.asarray(at) + (rng.uniform(-5, 5), rng.uniform(-6, 6), -1)
        line = foot + np.column_stack([rng.uniform(-.3, .1) * long * t, lean * long * t ** 1.5, long * t * (1 - .22 * abs(lean) * t)])
        ribbon(model, line, size * .085, rng.choice([0x5c8a34, 0x84a83c, 0x47752f]), tip=.12, rough=.8, finish=Finish('Grass'))
        if k < flower:
            spun(model, line[-1] + (0, 0, 1), (-.8, 0, .6), [(0, -1, 0), (size * .13, 1.2, .5), (size * .15, 2.4, 1), (size * .05, 1.8, 0), (0, 2.6, 0)], Stuff(rng.choice([0xfff0d8, 0xffc45c]), line=0, mottle=0, finish=Finish('Leaf')), rng, sides=6)


DOOR = -322., 74., 212.  # Y, half its width, and where the arch begins.


def many_doors(rng):
    made = Model('DeepFar27')
    sky = night(made, rng, rift=.6, line=-70, middle=700, wide=800)
    y, z = sight(488, 352, 2450)
    eclipse(made, sky, 2450, y, z, 126)
    # Ground out there leans to the one door that is open.
    for y0, z0, x, w, h, tilt, q in ((345, 190, 1050, 146, 165, 13, .52), (540, 262, 1700, 128, 150, 17, .5), (292, 372, 2250, 86, 100, 21, .5), (640, 392, 2000, 60, 76, 24, .5)):
        y, z = sight(y0, z0, x)
        island(made, rng, (x, y, z), w, h, tilt=tilt, split=2 if w > 130 else 1, turn=.4)
        start = len(made.parts['point'])
        f = Frame((x, y, z), roll=tilt)
        frame(made, rng, f((0, -.10 * w, -2)), w * .20, w * .74, band=w * .10, deep=w * .07, tilt=tilt, cuts=(1, 1), stuff=ISLE, gap=w * .05, fill=EMBER, grain=0, bevel=2, inset=0)
        kindle(made, start, 1.)
    for y0, z0, x, w in ((-900, 260, 1300, 130), (-1050, 380, 2000, 110), (960, 330, 1400, 110), (-452, 200, 2100, 80), (-160, 290, 1900, 62), (-505, 392, 2200, 66)):
        y, z = sight(y0, z0, x)
        island(made, rng, (x, y, z), w, w * 1.1, tilt=-rng.uniform(6, 18) * np.sign(y0 - DOOR[0]) * -1)
    y, half, spring = DOOR
    morning(made, 421, y, half, spring)
    return made


def layer27(rng):
    hall = Model('DeepHall27')
    rear = lambda y: 420 + 22 * np.sin(y * .011 + 2) + 15 * np.sin(y * .037) + 30 * np.exp(-((y - DOOR[0]) / 150) ** 2)
    ground(hall, rng, rear)
    loose(hall, rng, rear, 15, avoid=lambda y: -120 < y < 200)
    y, half, spring = DOOR
    portal(hall, rng, y, half, spring, x=398, band=42, deep=52, stuff=TRIM, foot=11)
    for k, (x0, w) in enumerate(((352, 138), (376, 122))):
        a = y - w
        while a < y + w - 4:
            b = min(a + rng.uniform(62, 96), y + w)
            b = y + w if y + w - b < 30 else b
            mason.block(hall, ((x0 + 452) / 2, (a + b) / 2, -2 + 5.5 * k), ((452 - x0) / 2, (b - a) / 2 - 1.6, 6 + 1. * k), TRIM, rng, chips=int(rng.random() < .4), hide=((0, 0, -1),))
            a = b
    leaf(hall, rng, (396, y - half - 6, 10), 2 * half - 4, spring)
    for k in range(13):
        q = rng.normal(0, 1)
        tuft(hall, rng, (rng.uniform(364, 386) if abs(q) < 1.1 else rng.uniform(382, 400), y + q * 62, 12 if abs(q) < 1.6 else 4), rng.uniform(15, 27), flower=int(rng.integers(0, 3)))
    # Other doorways lead nowhere.
    frame(hall, rng, (404, 596, 0), 62, 236, tilt=3., yaw=-9, cuts=(2, 1))
    pillar(hall, rng, (420, 716, 0), 30, 26, 168, cuts=1, lean=(0, -.12))
    for side, tilt, z in ((-1, 4, -14), (1, -5, 10)):
        raft(hall, rng, (150, side * 985, z), (250, 112), tilt=tilt)
        frame(hall, rng, (300, side * 975, z + 2), 58, 250 + 30 * side, band=34, tilt=-side * 5, yaw=side * 8)
    pillar(hall, rng, (392, -700, 0), 36, 30, 224, cuts=2, lean=(0, .06), aside=8)
    fringe(hall, rng)
    return hall, many_doors(rng)


# ── Layer 28: something looks back ─────────────────────────────────────────

GAZE = -348., 286., 190., 86.  # The middle of the eye, half its width, and half its height.


def almond(u, half, high, *, upper=True, droop=.16):
    """The edge of a lid, from the left corner (-1) to the right (1)."""
    u = np.asarray(u, np.float64)
    h = np.clip(1 - np.abs(u) ** 2.1, 0, 1) ** .92 * high
    return np.stack([u * half, (h if upper else -h) - droop * high * u], -1)


# The iris and hollow belong to the same eye. Its reflected lights and
# hairline veins use the untextured glow of the surrounding hall.
EYE = Finish('Crystal')
SHARD = ROSE.finished(EYE)


def iris(model, rng, x, y, z, r, pupil, *, power=1.):
    """Thin shards in three layers around a hole. They turn a little more in each layer, as if it had just found us."""
    ramp = [(0., 0xfff2fb), (.10, 0xffb0e4), (.34, 0xf060b8), (.68, 0x8c2f86), (1., 0x34123f)]
    keys = np.array([a for a, _ in ramp])
    colors = np.stack([linear(c) for _, c in ramp])

    def tone(q):
        return np.stack([np.interp(np.clip((q - pupil) / (r - pupil), 0, 1), keys, colors[:, k]) for k in range(3)], -1)
    for layer, (count, r0, r1, wide, swirl) in enumerate(((44, .55, 1.0, .105, .10), (34, .30, .80, .105, .22), (26, .02, .50, .115, .34))):
        a = np.linspace(0, 2 * np.pi, count, endpoint=False) + rng.normal(0, .25, count) / count * 6
        for k in range(count):
            i, o = pupil + (r - pupil) * r0 * rng.uniform(.9, 1.15), pupil + (r - pupil) * r1 * rng.uniform(.86, 1.02)
            m = i + (o - i) * rng.uniform(.30, .45)
            w = wide * rng.uniform(.8, 1.15) * m
            at = lambda q, t, d: (x - 5 * layer - d, y + np.cos(t) * q, z + np.sin(t) * q)
            s = swirl * rng.uniform(.8, 1.2)
            p = [at(i, a[k] - s, 0), at(m, a[k] - s * .4 - w / m, 0), at(o, a[k], 0), at(m, a[k] - s * .4 + w / m, 0), at(i, a[k] - s, 0), at(o, a[k], 0)]
            c = tone(np.array([i, m, o, m, i, o]))
            shade = rng.uniform(.75, 1.15)
            c = c * np.array([1.25, 1.1, 1.0, .5, .62, .5])[:, None] * shade
            emit(model, p, np.tile((-1., 0, 0), (6, 1)), (), SHARD, rng, tris=[(0, 1, 2), (4, 3, 5)], dye=np.clip(c, 0, 1), glow=1.25 * power)
    # The hole itself. It is the black sun of the halls above.
    a = np.linspace(0, 2 * np.pi, 49)
    q = np.array([0., .5, 1.])
    p = np.stack([np.full((3, 49), x - 18.), y + np.outer(q, np.cos(a)) * pupil, z + np.outer(q, np.sin(a)) * pupil], -1)
    props.sheet(model, p, dye=np.broadcast_to(linear(0x050308), (3, 49, 3)), glow=0, wear=0, finish=EYE)
    p = np.stack([np.stack([np.full(49, x - 19.), y + np.cos(a) * pupil * k, z + np.sin(a) * pupil * k], -1) for k in (.985, 1.035)])
    props.sheet(model, p, dye=np.broadcast_to(linear(0xfff0fa), (2, 49, 3)), glow=2.2, wear=0, finish=EYE)


def ball(model, rng, x, y, z, half, high, look, r, *, power=1.):
    """What an eye has instead of white: a deep, dark hollow that takes its color from the iris."""
    a = np.linspace(0, 2 * np.pi, 97)
    edge = np.concatenate([almond(np.cos(a[a <= np.pi]), half, high), almond(np.cos(a[a > np.pi]), half, high, upper=False)]) * 1.05
    q = np.linspace(0, 1, 14)
    middle = np.array(look)
    p = middle + (edge - middle)[None] * q[:, None, None]
    d = np.linalg.norm(p - middle, axis=-1)
    t = np.clip(np.exp(-np.maximum(d - r * .9, 0) / 24.), 0, 1)[..., None]
    fold = .8 + .3 * noise.value(np.stack([np.cos(a) * 5, np.sin(a) * 5, 0 * a], 1).astype(np.float32), 4)[None, :, None]
    c = np.asarray(linear(0x160a1d)) * (1 - t) + np.asarray(linear(0x6e2664)) * t * fold
    props.sheet(model, np.stack([x + 18 * (1 - q[:, None]) * np.ones(97), y + p[..., 0], z + p[..., 1]], -1), dye=c, glow=power, wear=0, finish=EYE)
    for t in (2.78, 3.0, 3.22, 3.46, 3.7, 2.5, -.32, -.08, .16, .42):
        t = t + rng.normal(0, .04)
        i = np.argmin(np.abs(a - t))
        e = edge[i] * .97
        far = middle + (e - middle) * min(1, (r * 1.08) / max(np.linalg.norm(e - middle), 1))
        if np.linalg.norm(e - middle) < r * 1.25:
            continue
        m = (e + far) / 2 + rng.normal(0, 7, 2)
        vein(model, rng, [(x - 2, y + v[0], z + v[1]) for v in (e, m, far)], 2.6, up=(-1, 0, 0), steps=3, bed=1.8, hot=0xb8509c, power=.5 * power)


def lids(model, rng, x, y, z, half, high, *, low=-30.):
    """The rift that the eye looks through. Its lids are masonry, and the rock around them stands apart in slabs."""
    u = np.linspace(-1, 1, 41)
    ways = np.linspace(0, 2 * np.pi, 13)[:-1] + rng.uniform(-.09, .09, 12) + .12
    middle = np.array([y, z])

    def edge(a, more=0.):
        """The rim of the eye in one direction, and its lid on top of that."""
        q = np.array([np.cos(a), np.sin(a)])
        both = np.concatenate([almond(u, half, high), almond(u[::-1], half, high, upper=False)])
        t = np.arctan2(both[:, 1] / high, both[:, 0] / half)
        k = np.argmin(np.abs(np.angle(np.exp(1j * (t - np.arctan2(q[1], q[0]))))))
        return middle + both[k] + unit((*(both[k] / (half ** 1.5, high ** 1.5)), 0))[:2] * more

    def rim(a):
        """Where the rock ends out there."""
        c, s = np.cos(a), np.sin(a)
        r = 1 / (np.abs(c / 262) ** 2.6 + np.abs(s / (232 if s > 0 else 300)) ** 2.6) ** (1 / 2.6)
        return middle + np.array([c * r * (1. if c < 0 else .96), s * r])
    for a, b in zip(ways, np.append(ways[1:], ways[0] + 2 * np.pi)):
        g = .018
        a0, a1, m = a + g, b - g, (a + b) / 2
        inner = [edge(q, 28) for q in (a0, m, a1)]
        reach = rng.uniform(.84, 1.08)
        outer = [rim(q) * 1. for q in (a0, m, a1)]
        outer = [i + (o - i) * reach * rng.uniform(.88, 1.1) for i, o in zip(inner, outer)]
        lift = rng.uniform(-10, 16)
        pts = [(x + 6, *q) for q in inner] + [(x - 24 - lift, *(q * .55 + p * .45)) for q, p in zip(inner, outer)] + [(x - 6 - lift, *q) for q in outer]
        pts += [(x + 84, *q) for q in inner] + [(x + rng.uniform(50, 90), *q) for q in outer]
        way = unit((0, *(outer[1] - inner[1])))
        planes = []
        if np.linalg.norm(outer[1] - inner[1]) > 96:
            planes = [((x, *(inner[1] * .5 + outer[1] * .5)), way + (rng.uniform(-.3, .3), *rng.uniform(-.4, .4, 2)))]
        cleave(model, rng, pts, planes, ROCK if rng.random() < .55 else STONE, gap=8, drift=1.6, turned=.8, fill=EMBER, bevel=6, inset=2.5, grain=46)
    for upper in (True, False):
        line = almond(u, half, high, upper=upper) + (y, z)
        surround(model, rng, line, 44 if upper else 34, x=x, deep=60, long=66, stuff=STONE, gap=4.5, side=-1 if upper else 1, lift=34 if upper else 22, bevel=6, inset=5)


def sleeper(model, rng, at, wide, deep, high, eye, *, lean=(0., 0.), power=.8, size=1.):
    """A stone with its eye shut. It is not asleep."""
    pillar(model, rng, at, wide, deep, high, where=(eye - .34,) if high < 300 else (eye - .46, eye - .24), lean=lean, taper=.86)
    x, y, z = at
    z1 = z + high * eye
    y1, x1 = y + lean[1] * high * eye, x + lean[0] * high * eye - deep * .99
    w = wide * .70 * size
    q = np.linspace(-1, 1, 9)
    line = np.column_stack([np.full(9, x1 - 1.5), y1 + q * w, z1 - (1 - q ** 2) * w * .34])
    vein(model, rng, line, 6.5 * size, up=(-1, 0, 0), steps=1, jag=0, bed=2.2, hot=0xffa8dc, power=power)
    for k in (-.55, -.18, .18, .55):
        a = np.array([x1 - 1.5, y1 + k * w, z1 - (1 - k ** 2) * w * .34 - 4])
        vein(model, rng, [a, a + (0, k * w * .28, -w * .24)], 3.4 * size, up=(-1, 0, 0), steps=1, jag=0, bed=2., hot=0xff90d0, power=power * .8)


def witness(rng):
    made = Model('DeepFar28')
    sky = night(made, rng, rift=.24, line=-70, middle=800, wide=700, stars=150)
    y, z = sight(420, 268, 1300)
    island(made, rng, (1300, y, z), 104, 124, tilt=4, split=1, lit=.8)
    start = len(made.parts['point'])
    sleeper(made, rng, (1296, y + 6, z - 3), 26, 20, 120, .66, power=.8, size=1.1)
    kindle(made, start, .8)
    for y0, z0, x, w in ((-900, 260, 1300, 120), (1010, 330, 1600, 110), (740, 372, 2300, 60)):
        y, z = sight(y0, z0, x)
        island(made, rng, (x, y, z), w, w * 1.1, tilt=rng.uniform(-6, 6), lit=.7)
    y, z, half, high = GAZE
    look = 16., -10.
    ball(made, rng, 512, y, z, half, high, look, 92)
    iris(made, rng, 508, y + look[0], z + look[1], 92, 36)
    # Two lamps burn in our hall, and there they are.
    for a, b, r in ((-19, 12, 3.2), (-11, 20, 2.1)):
        spun(made, (487, y + look[0] + a, z + look[1] + b), (-1, 0, 0), [(r, 0, 0), (r * .5, .8, 0), (0, 1, 0)], Stuff(0xffc070, glow=2.2, **PLAIN), rng, sides=8)
    return made


def layer28(rng):
    hall = Model('DeepHall28')
    rear = lambda y: 404 + 26 * np.sin(y * .012 + 1) + 18 * np.sin(y * .031 + 2)
    ground(hall, rng, rear)
    loose(hall, rng, rear, 13, avoid=lambda y: y < 200)
    y, z, half, high = GAZE
    lids(hall, rng, 456, y, z, half, high)
    sleeper(hall, rng, (396, 618, 0), 50, 38, 352, .70, lean=(0, -.04))
    sleeper(hall, rng, (420, 736, 0), 36, 30, 216, .66, lean=(0, .07))
    sleeper(hall, rng, (372, -738, 0), 42, 34, 262, .68, lean=(0, .05))
    for side, tilt, dz in ((-1, 4, -14), (1, -5, 10)):
        raft(hall, rng, (150, side * 985, dz), (250, 112), tilt=tilt)
    sleeper(hall, rng, (300, -990, -8), 54, 40, 372, .72, lean=(0, .05))
    sleeper(hall, rng, (290, 975, 10), 50, 38, 300, .70, lean=(0, -.06))
    # Rock that came along with it lies in front.
    for q, r in ((-556, 30), (-470, 22), (-212, 26), (-160, 17)):
        mason.rock(hall, (420, q, r * .3), r, ROCK, rng, cuts=9)
    fringe(hall, rng)
    return hall, witness(rng)


# ── Layer 29: the Gateway is visible from here ─────────────────────────────

def broken_arch(model, rng, at, half, spring, *, band=36., deep=30., gone=(3,), count=7, tilt=0., yaw=0., stuff=STONE, fill=ROSE, gap=10., cuts=(1, 1), **how):
    """An arch that lost its crown. The stones next to the gap have begun to drift."""
    f = Frame(at, yaw=yaw, roll=tilt)
    box = np.array([(i, j, k) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)], np.float64)
    for k, side in enumerate((-1, 1)):
        planes = [(f((0, side * (half + band / 2), spring * (i + 1 + rng.uniform(-.2, .2)) / (cuts[k] + 1))), f.way(unit((rng.uniform(-.2, .1), rng.choice([-1, 1]) * rng.uniform(.2, .5), 1)))) for i in range(cuts[k])]
        cleave(model, rng, f(box * (deep, band / 2, spring / 2 - 1.5) + (0, side * (half + band / 2), spring / 2)), planes, stuff, gap=gap, fill=fill, **how)
        # A capital, so that it was built and did not grow.
        cut(model, f, (-2, side * (half + band / 2), spring + band * .14), (deep * 1.16, band * .68, band * .16), stuff, rng, bevel=how.get('bevel', 4), inset=how.get('inset', 3), grain=0, light=1.15)
    a = np.linspace(np.pi, 0, count + 1)
    base = spring + band * .32
    for i in range(count):
        if i in gone:
            continue
        near = min((abs(i - g) for g in gone), default=9)
        m = (a[i] + a[i + 1]) / 2
        r = half * rng.uniform(.98, 1.02)
        out = half + band * rng.uniform(.98, 1.12)
        g = 2.2 / half
        corners = np.array([(d, np.cos(q) * w, base + np.sin(q) * w) for d in (-deep, deep) for q in (a[i] - g, a[i + 1] + g) for w in (r, out)])
        c = corners.mean(0)
        push = {1: rng.uniform(.10, .26), 2: rng.uniform(.0, .08)}.get(near, 0.) * band
        corners = (corners - c) @ mason.turn(0, rng.normal(0, 3 * (near == 1)), rng.normal(0, 9 * (near == 1) + 1)).T + c + (rng.uniform(-.2, .2) * push, np.cos(m) * push * .6, np.sin(m) * push * 1.4)
        mason.hew(model, f(corners), stuff, rng, chips=0, hide=(), wonky=(0, 0, 0), low=0, high=spring + half + band, bevel=how.get('bevel', 4), inset=how.get('inset', 4), grain=how.get('grain', 30))
    for g in gone:
        m = (a[g] + a[g + 1]) / 2
        for _ in range(2):
            q = m + rng.uniform(-.25, .25)
            mason.rock(model, f((rng.uniform(-10, 10), np.cos(q) * half * rng.uniform(1.05, 1.5), base + np.sin(q) * half * rng.uniform(1.1, 1.6))), band * rng.uniform(.10, .24), stuff, rng, cuts=7, grain=0)


def far_gate(model, rng, x, y, z, r):
    """A ring at the end of the way. From here it is a bright hair, and a little of what is behind it."""
    a = np.linspace(0, 2 * np.pi, 73)
    q = np.linspace(0, 1, 8)
    p = np.stack([np.full((8, 73), x + 6.), y + np.outer(q, np.cos(a)) * r * .88, z + np.outer(q, np.sin(a)) * r * .88], -1)
    t = np.clip(q, 0, 1)[:, None, None]
    dye = np.asarray(linear(0xffd284)) * (1 - t) + np.asarray(linear(0xff9ccc)) * t ** 1.6
    props.sheet(model, p, dye=np.broadcast_to(dye, (8, 73, 3)), glow=1.3, wear=0, rough=1)
    for w0, w1, d, c, g in ((.86, .915, 0., 0xffffff, 2.6),):
        p = np.stack([np.stack([np.full(73, x + d), y + np.cos(a) * r * w, z + np.sin(a) * r * w], -1) for w in (w0, w1)])
        props.sheet(model, p, dye=np.broadcast_to(linear(c), (2, 73, 3)), glow=g, wear=0, rough=1)
    start = len(model.parts['point'])
    n = 14
    for k in range(n):
        a0, a1 = 2 * np.pi * (k + .04) / n, 2 * np.pi * (k + .96) / n
        out = r * (1.20 if k % 2 else 1.13)
        corners = [(x + d, y + np.cos(q) * w, z + np.sin(q) * w) for d in (-r * .10, r * .10) for q in (a0, a1) for w in (r * .93, out)]
        mason.hew(model, corners, ISLE, rng, chips=0, bevel=1.6, inset=0, grain=0, wonky=(0, 0, 0), hide=())
    kindle(model, start, .8, side=(.10, .06, .12), above=(.5, .4, .55), below=(1., .4, .8))


def the_way(rng):
    made = Model('DeepFar29')
    x, r = 2200., 82.
    y, z = sight(-304, 380, x)
    s = (2590 + 2603) / (x + 2603)
    ys, zs = 50 + (y - 50) * s, 707 + (z - 707) * s
    sky = night(made, rng, rift=.7, line=-70, middle=ys, wide=620, stars=200, near=((ys, zs, 170, 165, 0x8a3f7c, .75), (ys, zs - 190, 120, 130, 0x7a3a74, .5)))
    far_gate(made, rng, x, y, z, r)
    # The steps begin at our feet. The last ones are already in its light.
    n = 18
    for k in range(n):
        t = (k + .5) / n
        x1 = 520 + (x - 60 - 520) * t ** 1.15
        y0 = -470 + 166 * t + 74 * np.sin(t * np.pi * 1.9) * (1 - .55 * t)
        z0 = 30 + 278 * t ** .90
        y1, z1 = sight(y0, z0, x1)
        w = 74 * (1 - t) ** 1.15 + 17
        start = len(made.parts['point'])
        f = Frame((x1, y1, z1), yaw=rng.uniform(-12, 12), roll=rng.normal(0, 2.5))
        a = np.linspace(0, 2 * np.pi, 5, endpoint=False) + .3
        pts = np.concatenate([[(i * w * .55, j * w * rng.uniform(.88, 1.05), 0) for i in (-1, 1) for j in (-1, 1)], [(i * w * .52, j * w * .96, -w * .20) for i in (-1, 1) for j in (-1, 1)], np.column_stack([np.cos(a) * w * .22, np.sin(a) * w * .42, -w * rng.uniform(.42, .72, 5)])])
        cleave(made, rng, f(pts), [(f((0, rng.uniform(-.4, .4) * w, 0)), f.way(unit((.1, 1, rng.uniform(-.4, .4)))))] if k % 3 == 1 else [], ISLE, gap=w * .10, drift=0, bevel=w * .05, inset=w * .04, grain=0, fill=EMBER, hide=((1, 0, 0),))
        kindle(made, start, .34 + 1.9 * t ** 1.5, above=(.80, .62, .80), side=(.20 + .5 * t ** 2, .13 + .3 * t ** 2, .22 + .4 * t ** 2))
    # Arches stood along it, two and two.
    for y0, z0, x1, w, tilt, gone in ((640, 214, 980, 118, 3, (3,)), (470, 288, 1420, 100, -4, (4, 5)), (342, 342, 1850, 80, 5, (2, 3)), (262, 384, 2250, 60, -3, (3,)),
                                      (-590, 262, 1250, 96, -4, (3, 4)), (-560, 372, 1900, 70, 5, (2,)), (-440, 432, 2250, 46, -4, (3,))):
        y1, z1 = sight(y0, z0, x1)
        island(made, rng, (x1, y1, z1), w, w * 1.05, tilt=tilt, split=1, turn=.4, lit=1.)
        start = len(made.parts['point'])
        f = Frame((x1, y1, z1), roll=tilt)
        broken_arch(made, rng, f((0, 0, -2)), w * .30, w * .56, band=w * .15, deep=w * .10, gone=gone, tilt=tilt, stuff=ISLE, fill=EMBER, gap=w * .05, bevel=1.6, inset=0, grain=0)
        kindle(made, start, 1.)
    for y0, z0, x1, w in ((-900, 260, 1300, 130), (980, 330, 1500, 110)):
        y1, z1 = sight(y0, z0, x1)
        island(made, rng, (x1, y1, z1), w, w * 1.1, tilt=rng.uniform(-6, 6))
    return made


def sack(model, rng, at, size, *, dye=0x8a7350, lean=0.):
    """Somebody tied it well."""
    s = size
    spun(model, at, unit((0, lean, 1)), [(s * .5, 0, 0), (s * .92, s * .12, .3), (s, s * .5, 0), (s * .82, s * 1.05, 0), (s * .34, s * 1.42, 0), (s * .24, s * 1.52, 1), (s * .42, s * 1.74, .6), (0, s * 1.70, 0)], Textile(dye, fabric=Fabric('Canvas', 1.28, .4), line=.3, mottle=.08), rng, sides=12, flutes=5, deep=.05 * s)
    c = np.asarray(at) + unit((0, lean, 1)) * s * 1.50
    t = np.linspace(0, 2 * np.pi, 9)[:-1]
    tube(model, c + np.stack([np.cos(t) * s * .27, np.sin(t) * s * .27, 0 * t], 1), s * .06, BRASS, rng, sides=5, closed=True, up=(0, 0, 1))


def layer29(rng):
    hall = Model('DeepHall29')
    rear = lambda y: 408 + 24 * np.sin(y * .012 + 3) + 20 * np.sin(y * .029) - 34 * np.exp(-((y + 330) / 90) ** 2)
    ground(hall, rng, rear)
    loose(hall, rng, rear, 16, avoid=lambda y: -540 < y < 200)
    # Three steps that still belong to us.
    for x, y, z, w, turn in ((436, -478, 6, 82, 5), (486, -436, 24, 70, -8)):
        raft(hall, rng, (x, y, z), (40, w), yaw=turn, tilt=rng.uniform(-2, 2))
    # Provisions. They were here before anyone.
    f = Frame((402, -238, 0), yaw=12)
    crate(hall, rng, f, 30, mark=True)
    crate(hall, rng, Frame((414, -172, 0), yaw=-9), 25)
    crate(hall, rng, Frame((408, -218, 60), yaw=-14), 21)
    sack(hall, rng, (372, -286, 0), 21, lean=-.12)
    sack(hall, rng, (356, -262, 0), 15, dye=0x9c6a4c, lean=.18)
    lantern(hall, rng, (408, -222, 60 + 42 + 18), 1., hook=0)
    # Arches on both sides, and none of them whole.
    broken_arch(hall, rng, (392, 612, 0), 78, 186, band=44, deep=34, gone=(3, 4), yaw=-6, tilt=1.5, cuts=(1, 2))
    broken_arch(hall, rng, (380, -664, 0), 62, 150, band=38, deep=30, gone=(2, 3), yaw=8, tilt=-2, cuts=(1, 1))
    for side, tilt, dz in ((-1, 4, -14), (1, -5, 10)):
        raft(hall, rng, (150, side * 985, dz), (250, 112), tilt=tilt)
        broken_arch(hall, rng, (300, side * 985, dz + 2), 66, 214, band=40, deep=32, gone=(3 + side,), yaw=side * 6, tilt=-side * 4)
    fringe(hall, rng)
    return hall, the_way(rng)


# ── Layer 30: the Origin Wound ─────────────────────────────────────────────

RING = 530., -262., 318.  # The middle of the Gateway. The ring itself is not carved here.
FOOT = np.array([575., -262.])  # Where the floor was torn from.


def _clip(poly, at, way):
    """What lies behind a line stays."""
    d = (poly - at) @ way
    out = []
    for i in range(len(poly)):
        j = (i + 1) % len(poly)
        if d[i] <= 0:
            out.append(poly[i])
        if (d[i] < 0) != (d[j] < 0) and d[i] != d[j]:
            out.append(poly[i] + (poly[j] - poly[i]) * d[i] / (d[i] - d[j]))
    return np.array(out) if len(out) > 2 else None


def torn(model, rng, rear, *, sides=880., rays=(-74, -47, -23, -2, 44, 74)):
    """A floor that broke outwards from one point. The light of that point still stands in its joints."""
    cx, cy = root.path(0)
    rays = np.radians(rays)
    seeds, marks = [], []
    r = 70.
    while r < 1560:
        d = 54 + .085 * r
        for k, a in enumerate(rays):
            for side in (-1, 1):
                q = a + side * d * .56 / r
                seeds.append(r * np.array([-np.cos(q), np.sin(q)]))
                marks.append((k, side))
        n = max(5, int(2 * np.pi * r / (d * 1.24)))
        for q in 2 * np.pi * (np.arange(n) + rng.uniform(0, 1)) / n + rng.uniform(-.26, .26, n) * 2 * np.pi / n:
            if np.abs(np.angle(np.exp(1j * (rays - q)))).min() * r > d * 1.0:
                seeds.append((r + rng.uniform(-.26, .26) * d) * np.array([-np.cos(q), np.sin(q)]))
                marks.append(None)
        r += d
    seeds = np.array(seeds) + FOOT
    near = lambda q: np.hypot(*(q - FOOT))
    for i, c in enumerate(seeds):
        x, y = c
        if x < -330 or x > rear(y) + 60 or abs(y) > sides + 60 or np.hypot(x - cx, y - cy) < 112 or (x < 424 and 360 < y < 472):
            continue
        poly = c + np.array([(-240, -240), (240, -240), (240, 240), (-240, 240)], np.float64)
        d = np.hypot(*(seeds - c).T)
        for j in np.argsort(d)[1:26]:
            way = (seeds[j] - c) / d[j]
            poly = _clip(poly, c + way * (d[j] / 2 - 1.3 - 2.6 * np.exp(-near(c) / 330)), way)
            if poly is None:
                break
        if poly is None:
            continue
        if marks[i]:
            k, side = marks[i]
            along = np.array([-np.cos(rays[k]), np.sin(rays[k])])
            across = np.array([np.sin(rays[k]), np.cos(rays[k])]) * side
            across = across if across @ (c - FOOT - along * ((c - FOOT) @ along)) > 0 else -across
            poly = _clip(poly, FOOT + across * (1.6 + 6.5 * np.exp(-near(c) / 480)) * rng.uniform(.6, 1.4), -across)
        # The shaft, the crevasse, and where the ground ends.
        home = np.array([min(x, 30.), 0]) if x < 30 else np.array([30., 0])
        way = c - home
        gap = np.linalg.norm(way)
        if x < 30:
            way, gap = np.array([0, np.sign(y)]), abs(y)
        else:
            way = way / gap
        if gap < 118:
            continue
        for at, out in ((home + way * 168, -way), ((-268, 0), np.array([-1., 0])), ((rear(y) + rng.uniform(-16, 16), y), unit((1, rng.uniform(-.25, .25), 0))[:2]), ((0, np.sign(y) * (sides + rng.uniform(-30, 30))), np.array([0, np.sign(y)]))):
            poly = _clip(poly, np.asarray(at, np.float64), out) if poly is not None else None
        if poly is not None and x < 430:
            poly = _clip(poly, np.array([0, 352. if y < 416 else 480.]), np.array([0, 1. if y < 416 else -1.]))
        if poly is None or 0.5 * abs(np.dot(poly[:, 0], np.roll(poly[:, 1], -1)) - np.dot(poly[:, 1], np.roll(poly[:, 0], -1))) < 420:
            continue
        lift = rng.uniform(-1.1, 1.3)
        slope = rng.normal(0, .004, 2)
        top = np.column_stack([poly, lift + (poly - c) @ slope])
        low = np.column_stack([c + (poly - c) * .97, np.full(len(poly), -30.)])
        bm = _hull(np.concatenate([top, low]))
        _finish(bm, model, SLAB, rng, bevel=3.6, inset=4.5, grain=34, hide=((0, 0, -1), (1, 0, 0)), order=0., low=-40, high=4, tone=None, soft=False, light=rng.uniform(.92, 1.1))
    # What shines through the joints. It is strongest where the floor was torn.
    u, v = np.meshgrid(np.arange(-262, 640, 22.), np.arange(-sides, sides + 1, 22.), indexing='ij')
    d = np.hypot(u - FOOT[0], v - FOOT[1])
    t = np.clip(1.2 * np.exp(-np.maximum(d - 60, 0) / 210.), 0, 1) * (.65 + .5 * noise.value(np.stack([u.ravel() * .012, v.ravel() * .012, 0 * u.ravel()], 1).astype(np.float32), 8).reshape(u.shape))
    for a in rays:
        off = np.abs((u - FOOT[0]) * np.sin(a) + (v - FOOT[1]) * np.cos(a))
        ahead = -(u - FOOT[0]) * np.cos(a) + (v - FOOT[1]) * np.sin(a) > 0
        t = np.maximum(t, ahead * np.exp(-(off / 20) ** 2) * np.exp(-np.maximum(d - 200, 0) / 640.))
    t = np.clip(t, 0, 1)[..., None]
    dye = np.asarray(linear(0x0a0610)) * (1 - t) + np.asarray(linear(0xff9ada)) * t
    bad = (u > np.vectorize(rear)(v) - 14) | (np.hypot(np.maximum(u - 30, 0), v) < 176) | ((np.abs(v - 416) < 74) & (u < 430))
    # In tiles, each at a height of its own: no piece of a hall may be longer than seven meters.
    for i in range(0, u.shape[0] - 1, 12):
        for k in range(0, u.shape[1] - 1, 12):
            part = np.s_[i:i + 13, k:k + 13]
            x, y, off = u[part], v[part], bad[part].ravel()
            index = np.arange(x.size).reshape(x.shape)
            quads = np.stack([index[:-1, :-1], index[1:, :-1], index[1:, 1:], index[:-1, 1:]], -1).reshape(-1, 4)
            quads = quads[~off[quads].any(1)]
            if len(quads):
                high = -3.2 - .35 * (i // 12 % 2 + 2 * (k // 12 % 2))
                emit(model, np.column_stack([x.ravel(), y.ravel(), np.full(x.size, high)]), np.tile((0, 0, 1.), (x.size, 1)), quads, ROSE, rng, dye=dye[part].reshape(-1, 3), glow=1.25)


def splinter(model, rng, at, toward, long, wide, *, stuff=ISLE, power=1., deep=.5):
    """A piece of the ground that points at the Gateway like iron at a magnet."""
    start = len(model.parts['point'])
    at, way = np.asarray(at, np.float64), unit(np.append(0, toward))
    side = np.cross((1., 0, 0), way)
    side = side / np.linalg.norm(side)
    pts = []
    for t, w in ((-.5, .34), (-.22, 1.), (.12, .74), (.5, .06)):
        for a in np.linspace(0, 2 * np.pi, 5, endpoint=False) + t * 2:
            pts.append(at + way * long * (t + rng.normal(0, .035)) + side * np.cos(a) * wide * w * rng.uniform(.8, 1.15) + np.array([1., 0, 0]) * np.sin(a) * wide * w * deep)
    planes = [(at + way * long * rng.uniform(-.2, .15), unit(way + side * rng.uniform(-.5, .5)))] if long > 70 and rng.random() < .55 else []
    cleave(model, rng, pts, planes, stuff, gap=long * .05, drift=long * .008, turned=1., fill=EMBER, bevel=wide * .07, inset=wide * .05, grain=0, hide=((1, 0, 0),))
    for k in range(start, len(model.parts['point'])):
        if model.parts['glow'][k].max() > .5:
            continue
        n = model.parts['normal'][k]
        front = np.clip(n @ way * 1.2, 0, 1)[:, None] ** 1.2
        tint = np.array([.13, .09, .17]) + front * np.array([1.9, .75, 1.45]) + np.clip(n[:, 2], 0, 1)[:, None] * np.array([.18, .15, .22])
        model.parts['dye'][k] = (model.parts['dye'][k] * tint * 2.2).astype(np.float32)
        model.parts['glow'][k] = np.full(len(n), .5 * power, np.float32)


def wound(model, rng, y, z, high, wide, sky):
    """The tear that everything here came from. It stands behind the ring, and the ring holds it.

    Its edge is as sharp as the crack was. What shines out of it is lost in the dark, little by little."""
    m = 15
    t = np.linspace(0, 1, m)
    t[1:-1] += rng.uniform(-.4, .4, m - 2) / m
    line = rng.normal(0, .20, m) * wide * np.array([.4, 1] * m)[:m] + 34 * np.sin(t * 5.2 + .6)
    left, right = (rng.uniform(.55, 1.4, m) for _ in (0, 1))
    left[1::2] *= .62
    right[::2] *= .66
    fine = np.linspace(0, 1, 150)

    def soft(v, much):
        """The same line, seen through mist."""
        k = np.exp(-.5 * (np.arange(-40, 41) / (much * len(fine))) ** 2)
        return np.convolve(np.pad(np.interp(fine, t, v), 40, 'edge'), k / k.sum(), 'valid')
    d = np.concatenate([np.linspace(0, .46, 7), .46 + 3.6 * np.linspace(.02, 1, 26) ** 1.4])
    far = np.clip((d - .4) / 1.6, 0, 1)
    shape = (.12 + .88 * np.sin(np.pi * fine) ** 1.7) * np.sin(np.pi * fine) ** .3
    rise = z + (fine[:, None] - .5) * high * (1 + .03 * np.minimum(d, 3))
    stops = (0, .40, .52, .95, 1.6, 2.5)
    tones = np.array([linear(k) for k in (0xfff4e6, 0xfff4e6, 0xffc4ea, 0xd873b8, 0x9a488c, 0x6c3068)])
    for hand, side in ((-1, left), (1, right)):
        path = np.interp(fine, t, line)[:, None] * (1 - far) + soft(line, .035)[:, None] * far
        reach = np.interp(fine, t, side)[:, None] ** (1 - .35 * far) * (1 - far) + soft(side, .05)[:, None] * far
        across = y + path + hand * wide * d * shape[:, None] * reach
        q = np.stack([across.ravel() * .011, rise.ravel() * .004, 0 * across.ravel()], 1)
        brush = (noise.value(q, 7) + .5 * noise.value(q * 2.3, 8)).reshape(across.shape)
        at = d * (1 + .22 * brush * np.clip((d - .46) / .5, 0, 1))
        dye = np.stack([np.interp(at, stops, tones[:, c]) for c in range(3)], -1)
        fade = np.clip((at - 1.2) / 2.6, 0, 1)[..., None]
        fade = fade * fade * (3 - 2 * fade)
        dye = dye * (1 - fade) + sky(across, rise) * fade
        props.sheet(model, np.stack([np.full_like(across, 2584.), across, rise], -1), dye=dye, glow=np.interp(at, (0, .4, .54, 1.2, 2.4), (1.8, 1.8, 1.35, 1.08, 1.)).ravel(), wear=0, rough=1)
    # These dark splinters still have cut faces. The light in each split
    # comes from the same EMBER core as on the nearer rocks.
    dark = Stuff(0x24102c, finish=Finish('Rock'), **PLAIN)
    for _ in range(16):
        q, side = rng.uniform(.12, .88), rng.choice([-1, 1])
        w = wide * np.sin(np.pi * q) * rng.uniform(1.3, 3.0)
        splinter(model, rng, (2560, y + np.interp(q, t, line) + side * w, z + (q - .5) * high), (-side, rng.uniform(-.5, .5)), wide * rng.uniform(.5, 1.3), wide * rng.uniform(.10, .2), stuff=dark, power=.7)


def origin(rng):
    made = Model('DeepFar30')
    s = (2590 + 2603) / (RING[0] + 2603)
    ys, zs = 50 + (RING[1] - 50) * s, 707 + (RING[2] - 707) * s
    sky = night(made, rng, rift=.55, line=-70, middle=ys, wide=700, stars=170, near=((ys, 110, 400, 330, 0x7c3872, .78),), under=560.)
    wound(made, rng, ys - 30, 96, 860, 104, sky)
    # Everything turns towards it, near and far.
    middle = np.array([RING[1], RING[2]])
    count = 0
    while count < 74:
        a, r = rng.uniform(0, 2 * np.pi), 345 + 900 * rng.random() ** 1.5
        y0, z0 = middle + r * np.array([np.cos(a), np.sin(a)])
        if not -1150 < y0 < 1150 or not 150 < z0 < 590 or (-60 < y0 < 200 and count % 3):
            continue
        x = rng.uniform(760, 1500) + .5 * r
        lim = 1467 - .2323 * (x + 2603)
        y, z = sight(y0, z0, x)
        size = (1.15 - .55 * rng.random()) * (.55 + .5 * r / 900)
        if z + 60 * size > lim or z < -120:
            continue
        splinter(made, rng, (x, y, z), middle - (y0, z0), 120 * size * rng.uniform(.5, 1.6), 30 * size * rng.uniform(.6, 1.3), power=np.clip(1.25 - r / 1300, .35, 1))
        count += 1
    for y0, z0, x, w, tilt in ((560, 226, 1050, 128, 15), (720, 330, 1600, 110, 20), (400, 330, 1900, 84, 17), (-700, 250, 1200, 100, -15)):
        y, z = sight(y0, z0, x)
        island(made, rng, (x, y, z), w, w * 1.1, tilt=tilt, split=1, lit=.75, turn=.4)
        for k in range(3):
            q = (k - 1) * w * .5
            f = Frame((x, y, z), roll=tilt)
            splinter(made, rng, f((0, q, w * .30)), f.way((0, -np.sign(tilt) * .55, 1))[1:], w * rng.uniform(.5, .95), w * .10, power=.8)
    return made


def layer30(rng):
    hall = Model('DeepHall30')

    def rear(y):
        out = _soft(330, 262, np.abs(y - RING[1]))
        return 412 + 22 * np.sin(y * .012 + 1) + 16 * np.sin(y * .033) + 196 * out
    ground(hall, rng, rear, plates=lambda: torn(hall, rng, rear), glow=1.5)
    loose(hall, rng, rear, 12, avoid=lambda y: -640 < y < 200)
    # Stones stand to both sides and bow.
    pillar(hall, rng, (404, 640, 0), 46, 36, 372, cuts=3, lean=(0, -.30), tip=-.8, aside=5)
    pillar(hall, rng, (424, 752, 0), 38, 30, 262, cuts=2, lean=(0, -.36), tip=-.8)
    pillar(hall, rng, (416, 540, 0), 28, 24, 176, cuts=1, lean=(0, -.34), tip=-.8)
    pillar(hall, rng, (392, -742, 0), 44, 34, 300, cuts=2, lean=(0, .30), aside=5)
    pillar(hall, rng, (372, -664, 0), 26, 22, 150, cuts=1, lean=(0, .34))
    for side, tilt, dz in ((-1, 4, -14), (1, -5, 10)):
        raft(hall, rng, (150, side * 985, dz), (250, 112), tilt=tilt)
        pillar(hall, rng, (300, side * 985, dz + 2), 52, 40, 400 - 40 * side, cuts=3, lean=(0, -side * .28), tip=-side * .8)
        pillar(hall, rng, (250, side * 905, dz + 2), 30, 26, 190, cuts=1, lean=(0, -side * .34), tip=-side * .8)
    # She was here before us and left a light for the way back.
    pillar(hall, rng, (408, 232, 0), 26, 24, 104, cuts=1, stuff=TRIM, tip=0)
    lantern(hall, rng, (404, 232, 122), 1.05, hook=0)
    for q, r in ((196, 12), (270, 15), (252, 8)):
        mason.rock(hall, (396, q, r * .3), r, STONE, rng, cuts=8)
    # The ground under the ring is as thick as an island.
    for y, w, deep in ((-470, 74, 60), (-372, 84, 80), (-262, 90, 92), (-150, 84, 78), (-54, 70, 56)):
        mason.rock(hall, (520, y, -30 - deep * .5), (74, w, deep * .62), ROCK, rng, cuts=9, lean=(-.2, 0, -.6), spin=rng.uniform(-8, 8), hide=((1, 0, 0),))
    fringe(hall, rng)
    return hall, origin(rng)


# ── Light ──────────────────────────────────────────────────────────────────

def shine(at, through, candela, wide, color=0xffdca0, soft=8):
    """A beam that a visible source throws into the hall."""
    return Lamp(at, color, candela * rig.BALL, soft, 'SPOT', aim=np.subtract(through, at), shape=(np.radians(2 * wide), .35), role='K')


def lights(layer):
    """The key lies low behind the hall, and a second light comes from under the floor. Both draw edges and nothing else."""
    lamps = [rig.key('void'), Lamp((620, 120, -60), 0xf5b4de, 230 * rig.BALL, 30, 'SPOT', aim=(-680, -60, 220), shape=(np.radians(110), .6), role='A'), rig.card('void')]
    lamps += [rig.lantern('void', (66, y, 205)) for y in (-172, 172)]
    if layer == 26:
        lamps += [Lamp((436, -412, 224), 0xffb45a, 7 * rig.BALL, 9)]
        lamps += [Lamp((500, -330, 120), 0xffb9e8, 9 * rig.BALL, 40, role='W', shadow=False), Lamp((560, -200, 330), 0xffb9e8, 6 * rig.BALL, 40, role='W', shadow=False)]
    if layer == 27:
        y, half, spring = DOOR
        lamps[0].power *= .62
        lamps[1].power *= .8
        lamps += [shine((1000, y - 96, 620), (424, y, 170), 660, 14), Lamp((392, y + 6, 150), 0xffd49a, 5 * rig.BALL, 30, role='W', shadow=False)]
    if layer == 28:
        y, z, half, high = GAZE
        lamps[0].power *= .40
        lamps[1].power *= .55
        lamps += [Lamp((440, y + 16, z - 10), 0xff8fd4, 22 * rig.BALL, 40, role='A', shadow=False), shine((440, y + 16, z - 12), (60, y + 180, 20), 160, 15, color=0xff9cd8, soft=30)]
    if layer == 29:
        lamps[0].power *= .85
        lamps += [Lamp((384, -226, 128), 0xffb45a, 6 * rig.BALL, 9), Lamp((640, -420, 330), 0xffc4ee, 22 * rig.BALL, 50, role='W', shadow=True)]
    if layer == 30:
        x, y, z = RING
        lamps[0].power *= .55
        lamps[1].power *= .8
        lamps += [shine((1240, y - 70, 640), (x, y, z - 20), 260, 22, color=0xffc4ee, soft=26), Lamp((384, 238, 126), 0xffb45a, 5 * rig.BALL, 9), Lamp((250, 62, 90), 0xf384cb, 10 * rig.BALL, 20, role='C'),
                  Lamp((430, y, 26), 0xff9ada, 6 * rig.BALL, 60, role='A', shadow=False)]
    return lamps


def build(layer):
    rng = np.random.default_rng(2600 + layer)
    hall, far = {26: layer26, 27: layer27, 28: layer28, 29: layer29, 30: layer30}[layer](rng)
    return dict(hall=hall, far=far, lamps=lights(layer))

"""Layers 13 to 18. A drowned kingdom where everything points down, and the sea stands behind its gates."""
import numpy as np

from fabrics import Fabric, Finish

from . import mason, noise, props, rig, shell
from .kit import Clay, Lamp, Model, Paint, capsule, linear, mix
from .mason import Stuff

STONE = Stuff(0x637477, 0x77786c, vary=(5, .025, .045), line=.30, finish=Finish('Stone'))            # Above the tide,
WET = Stuff(0x394a4d, 0x475044, vary=(6, .03, .04), line=.34, finish=Finish('Stone'), polished=.62)      # and below it.
TRIM = Stuff(0x849695, 0x8c8c7b, line=.32, vary=(4, .02, .04), finish=Finish('Stone'))
TIDE = Stuff(0x8a583e, 0x9c5733, vary=(5, .05, .06), often=.3, finish=Finish('Stone'))                # How high the water rises.
RIM = Stuff(0x66777a, 0x707469, line=.30, vary=(4, .02, .04), finish=Finish('Stone'))
SLAB = Stuff(0x333f46, 0x3d4841, top=.14, vary=(6, .03, .035), finish=Finish('Stone'), polished=.44)
ROCK = Stuff(0x3a474d, 0x46504a, vary=(6, .03, .05), finish=Finish('Rock'))
SOIL = Stuff(0x1d272c, vary=(2, .01, .01), finish=Finish('Soil'))
MORTAR = 0x1c282b
RUST = Stuff(0x8a4c30, 0x5b3a30, vary=(6, .06, .07), line=.42, often=.25, finish=Finish('Iron'), polished=.80)
VERDIGRIS = Stuff(0x4f7a6e, 0x7a6a45, vary=(6, .04, .04), line=.55, often=.2, finish=Finish('Bronze'), polished=.52)
BRONZE = Stuff(0xa07a42, 0x6f7d5c, vary=(3, .03, .04), line=.5, mottle=.04, finish=Finish('Bronze'))
GOLD = Stuff(0xd8a648, vary=(2, .02, .03), line=.5, mottle=.03, finish=Finish('Gold'))
# The sentry wears carved stone folds under a bronze cuirass.
CLOTH = Stuff(0x4a5b60, 0x3f5250, vary=(4, .03, .04), line=.25, finish=Finish('Stone'))
# Negative shapes for visor slits, pupils and keyholes.
BLACK = Stuff(0x0f1a1c, rough=1, vary=(0, 0, 0), line=0, top=0, mottle=0, warm=0)
SHELL = Stuff(0xa8a893, 0x8a9384, vary=(6, .04, .08), line=.3, mottle=0, finish=Finish('Bone'))
CORAL = Paint(0x5b1f18, 0xc05a34, 0xf4b184, jitter=.05, edge=.5, finish=Finish('Bone'), polished=.8)
BONE = Paint(0x5a5a50, 0xb4ab92, 0xeae2c8, jitter=.05, edge=.45, finish=Finish('Bone'))

TIDELINE = 184.


# ── Tools ──────────────────────────────────────────────────────────────────

class Frame:
    """Where a piece stands. X is away from the viewer, Y right and Z up, all before it was turned."""
    def __init__(self, at=(0, 0, 0), yaw=0., pitch=0., roll=0., size=1.):
        self.at, self.turned, self.size = np.asarray(at, np.float64), mason.turn(yaw, pitch, roll), size

    def __call__(self, p):
        return (np.asarray(p, np.float64) * self.size) @ self.turned.T + self.at

    def way(self, v):
        return np.asarray(v, np.float64) @ self.turned.T

    def then(self, at=(0, 0, 0), yaw=0., pitch=0., roll=0., size=1.):
        """A part that moves with this one."""
        out = Frame(self(at), size=self.size * size)
        out.turned = self.turned @ mason.turn(yaw, pitch, roll)
        return out


def unit(v):
    v = np.asarray(v, np.float64)
    return v / max(np.linalg.norm(v), 1e-9)


def emit(model, p, n, quads, stuff, rng, *, tris=(), edge=0., t=None, tone=None, light=1., glow=None, dye=None, order=0.):
    """Paint points and join them. Every face looks where its normals point."""
    p, n = np.asarray(p, np.float32), np.asarray(n, np.float32)
    n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    faces = []
    for f, wide in ((tris, 3), (quads, 4)):
        f = np.asarray(f, np.int64).reshape(-1, wide)
        if len(f):
            way = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, -1]] - p[f[:, 0]])
            wrong = (way * n[f].mean(1)).sum(1) < 0
            f[wrong] = f[wrong][:, ::-1]
        faces.append(f)
    edge = np.broadcast_to(np.asarray(edge, np.float32), len(p))
    if t is None:
        t = (p[:, 2] - p[:, 2].min()) / max(float(np.ptp(p[:, 2])), 1.)
    tone = stuff.draw(rng) if tone is None else tone
    if dye is None:
        dye = stuff.paint(tone, p, n, np.asarray(t, np.float32), edge, np.zeros(len(p), np.float32), int(rng.integers(1 << 20))) * light
    model.join(*faces, point=p, normal=n, dye=dye, rough=np.clip(stuff.rough - .08 * (edge > .9), .05, .98), metal=stuff.metal, glow=stuff.glow if glow is None else glow,
               spec=stuff.spec, selector=stuff.selector, wear=stuff.wear, ember=stuff.ember, order=order)


def spun(model, at, axis, profile, stuff, rng, *, sides=24, turned=0., flutes=0, deep=0., twist=0., squash=(1., 1.), arc=None, u=None, size=1., **how):
    """A turned form around any axis: rows of (radius, way along the axis, edge)."""
    rows = np.asarray(profile, np.float64)
    axis = unit(axis)
    u = np.array([1., 0, 0]) if u is None and abs(axis[2]) > .9 else np.cross(axis, (0, 0, 1.)) if u is None else np.asarray(u, np.float64)
    u = unit(u - axis * (u @ axis))
    v = np.cross(axis, u)
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False) + turned if arc is None else np.linspace(*arc, sides)
    along = (rows[:, 1] - rows[0, 1]) / max(np.ptp(rows[:, 1]), 1e-6)
    r = rows[:, :1] + 0 * a[None]
    if flutes:
        r = r - deep * np.clip(np.cos((a[None] + twist * along[:, None]) * flutes), -.35, 1) * (rows[:, 2:3] < .5)
    p = np.asarray(at) + size * (axis * rows[:, 1:2, None].reshape(-1, 1, 1) + r[..., None] * (np.cos(a)[:, None] * u * squash[0] + np.sin(a)[:, None] * v * squash[1]))
    i = np.arange(len(rows) * sides).reshape(len(rows), sides)
    j = np.roll(i, -1, 1) if arc is None else i[:, 1:]
    i = i if arc is None else i[:, :-1]
    quads = np.stack([i[:-1], j[:-1], j[1:], i[1:]], -1).reshape(-1, 4)
    flat = p.reshape(-1, 3)
    ways = np.cross(flat[quads[:, 2]] - flat[quads[:, 0]], flat[quads[:, 3]] - flat[quads[:, 1]])
    n = np.zeros_like(flat)
    for k in range(4):
        np.add.at(n, quads[:, k], ways)
    # The pole of a dome looks along the axis.
    flat_ = np.linalg.norm(n, axis=1) < 1e-6
    n[flat_] = axis
    emit(model, flat, n, quads, stuff, rng, edge=np.repeat(rows[:, 2], sides), **how)


def tube(model, line, radius, stuff, rng, *, sides=6, closed=False, up=None, turned=0., squash=1., edge=0., **how):
    """A bar, a cord or a hoop along points in space."""
    line = np.asarray(line, np.float64)
    way = (np.roll(line, -1, 0) - np.roll(line, 1, 0)) if closed else np.gradient(line, axis=0)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    if up is None:
        side = np.cross(way[0], (0, 0, 1.) if abs(way[0][2]) < .9 else (1., 0, 0))
        us = []
        for w in way:
            side = unit(side - w * (side @ w))
            us.append(side)
        us = np.array(us)
    else:
        us = np.asarray(up, np.float64) - way * (way @ np.asarray(up, np.float64))[:, None]
        us /= np.maximum(np.linalg.norm(us, axis=1, keepdims=True), 1e-9)
    vs = np.cross(way, us)
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False) + turned
    r = np.broadcast_to(np.asarray(radius, np.float64), len(line))[:, None, None]
    out = np.cos(a)[None, :, None] * us[:, None] + np.sin(a)[None, :, None] * vs[:, None] * squash
    p = (line[:, None] + r * out).reshape(-1, 3)
    n = out.reshape(-1, 3)
    m = len(line)
    i = np.arange(m * sides).reshape(m, sides)
    j = np.roll(i, -1, 1)
    quads = np.stack([i, j, np.roll(j, -1, 0), np.roll(i, -1, 0)], -1)
    quads = (quads if closed else quads[:-1]).reshape(-1, 4)
    if not closed:
        p, n = np.concatenate([p, line[[0, -1]]]), np.concatenate([n, [-way[0], way[-1]]])
        tris = np.concatenate([np.stack([np.full(sides, m * sides), i[0], j[0]], 1), np.stack([np.full(sides, m * sides + 1), i[-1], j[-1]], 1)])
    else:
        tris = ()
    emit(model, p, n, quads, stuff, rng, tris=tris, edge=edge, **how)


def offset(outline, by):
    """The same outline, a little smaller. It has to run against the clock."""
    q = np.asarray(outline, np.float64)
    e = np.roll(q, -1, 0) - q
    n = np.stack([e[:, 1], -e[:, 0]], 1) / np.maximum(np.linalg.norm(e, axis=1, keepdims=True), 1e-9)
    before = np.roll(n, 1, 0)
    m = (n + before) / np.maximum(1 + (n * before).sum(1, keepdims=True), .45)
    return q - m * by


def plate(model, outline, stuff, rng, *, frame, deep=10., bevel=3., band=5., split=1, tone=None, back=False, **how):
    """A flat piece of any outline (y, z), its front at x 0 of the frame, with a cut edge and a painted ring."""
    from mathutils import Vector
    from mathutils.geometry import tessellate_polygon
    q = np.asarray(outline, np.float64)
    if (q[:, 0] * np.roll(q[:, 1], -1) - q[:, 1] * np.roll(q[:, 0], -1)).sum() < 0:
        q = q[::-1]
    m = len(q)
    one, two = offset(q, bevel), offset(q, bevel + band)
    lift = lambda d, a: np.column_stack([np.full(len(a), float(d)), a])
    e = np.roll(q, -1, 0) - q
    side = np.stack([0 * e[:, 0], e[:, 1], -e[:, 0]], 1) / np.maximum(np.linalg.norm(e, axis=1, keepdims=True), 1e-9)
    p, n, edge, quads, tris = [], [], [], [], []
    count = 0

    def strip(a, b, na, nb, ea, eb):
        nonlocal count
        for k in range(m):
            j = (k + 1) % m
            p.extend([a[k], a[j], b[j], b[k]])
            n.extend([na[k], na[k], nb[k], nb[k]])
            edge.extend([ea, ea, eb, eb])
            quads.append(np.arange(4) + count)
            count += 4
    ahead = np.tile([-1., 0, 0], (m, 1))
    lean = side + ahead
    strip(lift(deep, q), lift(bevel, q), side, side, 0, 0)
    strip(lift(bevel, q), lift(0, one), lean, lean, 1., 1.)
    strip(lift(0, one), lift(0, two), ahead, ahead, .35, 0)
    cap = lift(0, two)
    faces = np.array(tessellate_polygon([[Vector((a, b, 0)) for a, b in two]]), np.int64)
    for _ in range(split):
        mids = [(cap[faces[:, i]] + cap[faces[:, (i + 1) % 3]]) / 2 for i in range(3)]
        k = len(cap)
        f = len(faces)
        cap = np.concatenate([cap, *mids])
        x, y, z = (np.arange(f) + k + i * f for i in range(3))
        faces = np.concatenate([np.stack(v, 1) for v in ((faces[:, 0], x, z), (x, faces[:, 1], y), (z, y, faces[:, 2]), (x, y, z))])
    tris = [faces + count]
    p.extend(cap)
    n.extend(np.tile([-1., 0, 0], (len(cap), 1)))
    edge.extend(np.zeros(len(cap)))
    count += len(cap)
    if back:
        tris.append(faces + count)
        p.extend(cap + (deep, 0, 0))
        n.extend(np.tile([1., 0, 0], (len(cap), 1)))
        edge.extend(np.zeros(len(cap)))
    emit(model, frame(np.array(p)), frame.way(np.array(n)), np.array(quads), stuff, rng, tris=np.concatenate(tris), edge=np.array(edge), tone=tone, **how)


def cut(model, frame, middle, half, stuff, rng, *, top=(1., 1.), shift=(0., 0.), spin=(0, 0, 0), **how):
    """A hewn block in a frame. Its upper end may be narrower and stand to the side."""
    c = mason._SIGNS.astype(np.float64) * np.asarray(half, np.float64)
    high = c[:, 2] > 0
    c[high, :2] = c[high, :2] * np.asarray(top) + np.asarray(shift)
    how.setdefault('wonky', (0, 0, 0))
    how.setdefault('chips', 0)
    how.setdefault('hide', ())
    mason.hew(model, frame(c @ mason.turn(*spin).T + np.asarray(middle)), stuff, rng, **how)


def wheel(model, rng, stuff, middle, r0, r1, deep, count, *, start=0., gap=3., tilt=0., skip=(), rough=(0, .02, .02), uneven=.0, frame=None, **how):
    """Wedge stones that close to a ring. It faces the viewer."""
    frame = frame or Frame(middle)
    a = np.linspace(0, 2 * np.pi, count, endpoint=False) + start
    a = a + rng.normal(0, uneven, count) / count
    a = np.append(a, a[0] + 2 * np.pi)
    for i in range(count):
        if i in skip:
            continue
        corners = [(d + tilt * (q == r1), np.cos(b) * q, np.sin(b) * q) for d in (0, deep) for b, s in ((a[i], 1), (a[i + 1], -1)) for q in (r0, r1) for b in (b + s * gap / 2 / q,)]
        # Corners come as x, y, z, each low before high. The wedge may be turned, as only the front matters to the chisel.
        mason.hew(model, frame(np.array(corners)), stuff, rng, wonky=rough, **how)


# ── Growth and water ───────────────────────────────────────────────────────

def kelp(model, rng, foot, long, *, wide=13., hang=False, sway=.22, light=1., glow=0.):
    """One long leaf with a rib and a ruffled edge."""
    rows, cols = max(8, int(long / 11)), 5
    v, u = np.meshgrid(np.linspace(0, 1, rows), np.linspace(-1, 1, cols), indexing='ij')
    a, b, c = rng.uniform(0, 6, 3)
    bend = sway * long * (np.sin(v * rng.uniform(2.6, 4.2) + a) - np.sin(a)) * v ** .6
    turned = .5 * np.sin(v * 5 + b) + rng.uniform(-.4, .4)
    w = wide * np.clip(np.sin(np.pi * np.clip(v * .94 + .06, 0, 1)) ** .55, .12, 1)
    x = foot[0] + .35 * bend * np.sin(b) + u * w * np.sin(turned) + 2.2 * np.sin(v * long * .11 + c + u * 1.4) * np.abs(u) - 2.4 * (1 - np.abs(u))
    y = foot[1] + bend + u * w * np.cos(turned)
    z = foot[2] + (-1 if hang else 1) * v * long
    t = np.clip(.25 + .55 * v - .22 * (np.abs(u) < .3) + .25 * (np.abs(u) > .8), 0, 1) * rng.uniform(.8, 1.15)
    dye = mix(np.broadcast_to(linear(0x26331f), (*t.shape, 3)), np.broadcast_to(linear(0x76813f), (*t.shape, 3)), t) * light
    props.sheet(model, np.stack([x, y, z], -1), dye=dye, glow=glow, thick=1.4, finish=Finish('Leaf'))


def weeds(model, rng, spots):
    """Leaves that still stand as if the water were here: (x, y, count, height)."""
    for x, y, count, high in spots:
        for _ in range(count):
            kelp(model, rng, (x + rng.uniform(-16, 16), y + rng.uniform(-24, 24), -2), high * rng.uniform(.55, 1.1), wide=rng.uniform(7, 11), sway=.16, light=.9)


def coral(model, rng, at, size, *, paint=CORAL, arms=5, flat=.35, order=4, thick=.075, lean=(-.25, 0), light=None):
    """A bush that has grown under water: thick limbs with round ends."""
    at = np.asarray(at, np.float64)
    reach = np.array([size * .8, size * 1.15, size * 1.35])
    c = Clay(at - (reach[0], reach[1], 8), at + reach, max(1.9, size * .034))
    lo, hi = c.low, c.low + c.dims * c.voxel

    def grow(p, way, r, long, depth):
        q = p + way * long
        if (q < lo + r).any() or (q > hi - r).any():
            return
        c.add(lambda x: capsule(x, p, q, r, r * .84), np.minimum(p, q) - r, np.maximum(p, q) + r, 0, r * .8)
        if depth == 0:
            c.add(lambda x: capsule(x, q, q + (0, 0, .1), r * 1.12), q - 1.3 * r, q + 1.3 * r, 0, r * .5)
            return
        for s in rng.permutation([-1, 1]) if depth > 1 or rng.random() < .8 else (0,):
            bend = np.array([rng.normal(0, .5) * flat, s * rng.uniform(.45, .85), rng.uniform(.25, .7)])
            grow(q, unit(way + bend), r * .82, long * rng.uniform(.68, .9), depth - 1)
    for i in range(arms):
        a = (i + .5) / arms * 2 - 1
        grow(at + (0, a * size * .12, 0), unit((lean[0] + rng.normal(0, .3) * flat, lean[1] + a * .9, 1.)), size * thick * rng.uniform(.9, 1.2), size * rng.uniform(.30, .40), order - 2)
    model.clay(c, {0: paint}, shade=None if light is None else lambda p, n, dye, *_: dye * light)


def barnacles(model, rng, spots, ways, *, size=(4, 9), stuff=SHELL):
    """Little cones with a dark mouth, close together."""
    for at, way in zip(spots, ways):
        r = rng.uniform(*size)
        h = r * rng.uniform(.6, 1.)
        spun(model, at, unit(way) + rng.normal(0, .15, 3), [(r, -1, 0), (r * .92, h * .3, .2), (r * .56, h, 1), (r * .36, h * .96, .5), (r * .28, h * .55, 0)], stuff, rng, sides=7, turned=rng.uniform(0, 1))
        tone = Stuff(0x2a3331, vary=(0, 0, 0), line=0, top=0, mottle=0, finish=Finish('Skin'))
        spun(model, at, way, [(r * .32, h * .58, 0), (0, h * .56, 0)], tone, rng, sides=6)


def crust(model, rng, at, reach, count, *, size=(4, 9), way=(-1, 0, 0)):
    """A patch of barnacles on something that faces the viewer."""
    way = unit(way)
    side, up = unit(np.cross(way, (0, 0, 1))), np.array([0, 0, 1.])
    q = rng.normal(0, .42, (count, 2)) * reach
    barnacles(model, rng, np.asarray(at) + q[:, :1] * side + q[:, 1:] * up, [way] * count, size=size)


def pool(model, rng, at, rx, ry, *, z=.7, dye=0x1c3a3e, rim=0x24464a, seed=0, glow=0., wobble=.2, middle=None):
    """Standing water with a thin light lip."""
    a = np.linspace(0, 2 * np.pi, 56, endpoint=False)
    r = 1 + wobble * noise.fbm(np.stack([np.cos(a) * 1.4 + seed * 7.7, np.sin(a) * 1.4, 0 * a], 1), 3, seed)
    ring = np.array([0., .35, .7, .93, .965, 1.])
    p = np.stack([at[0] + np.outer(ring, np.cos(a) * r) * rx, at[1] + np.outer(ring, np.sin(a) * r) * ry, np.full((6, 56), z)], -1)
    p[-1, :, 2] -= 1.4
    i = np.arange(6 * 56).reshape(6, 56)
    j = np.roll(i, -1, 1)
    quads = np.stack([i[:-1], j[:-1], j[1:], i[1:]], -1).reshape(-1, 4)
    n = np.tile([0, 0, 1.], (6 * 56, 1))
    out = np.stack([np.cos(a), np.sin(a), 0 * a], 1)
    n[-56 * 2:-56] += .5 * out
    n[-56:] += 1.2 * out
    color = np.tile(linear(dye), (6 * 56, 1))
    if middle is not None:
        t = np.repeat(np.clip(1 - ring / .93, 0, 1) ** .8, 56)[:, None]
        color = color * (1 - t) + np.asarray(linear(middle))[None] * t
    color[-56 * 2:] = linear(rim)
    water = Stuff(dye, wear=0., line=0, top=0, mottle=0, finish=Finish('Water', wear=1.))
    emit(model, p.reshape(-1, 3), n, quads, water, rng, dye=color, glow=glow)


def sea(model, x0, x1, y0, y1, z, *, near=0x1c5b5c, away=0x5fb3a6, glow=.12, waves=1., cells=(46, 60), seed=3):
    """Water that lies in a far room and holds the picture of what stands in it."""
    x, y = np.meshgrid(np.linspace(x0, x1, cells[0]), np.linspace(y0, y1, cells[1]), indexing='ij')
    p = np.stack([x, y, np.full_like(x, z)], -1).reshape(-1, 3)
    # Long swells across the view. They pull every reflection into streaks.
    w = noise.fbm(np.stack([p[:, 0] * .021, p[:, 1] * .0052, 0 * p[:, 0]], 1), 2, seed)
    n = np.stack([.05 * waves * w, .012 * waves * noise.value(p * .013, seed + 4), np.ones(len(p))], 1)
    t = np.clip((x.ravel() - x0) / (x1 - x0), 0, 1)
    color = mix(np.broadcast_to(linear(near), p.shape), np.broadcast_to(linear(away), p.shape), np.clip(t ** .7 + .10 * np.round(w * 2), 0, 1))
    i = np.arange(len(p)).reshape(x.shape)
    quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 4)
    water = Stuff(near, wear=0., line=0, top=0, mottle=0, finish=Finish('Water', wear=1.))
    emit(model, p, n, quads, water, np.random.default_rng(seed), dye=color, glow=glow)


# ── What the kingdom built ─────────────────────────────────────────────────

class Opening:
    """A hole in a wall. `shape(z, pad)` is half its width at a height, or None."""
    def __init__(self, y, shape, top=None):
        self.y, self.shape, self.top = y, shape, top

    def span(self, z, pad=0.):
        h = self.shape(z, pad)
        return None if h is None or h <= 0 else (self.y - h, self.y + h)

    def inside(self, y, z, pad=0.):
        h = np.array([self.shape(float(c), pad) or -1. for c in np.ravel(z)]).reshape(np.shape(z))
        return np.abs(y - self.y) < h


def gate(y, half, spring, foot=-99.):
    """Upright sides and a round head."""
    def shape(z, pad):
        if z < foot - pad:
            return None
        if z <= spring:
            return half + pad
        q = (half + pad) ** 2 - (z - spring) ** 2
        return np.sqrt(q) if q > 0 else None
    return Opening(y, shape)


def eye(y, z0, r):
    def shape(z, pad):
        q = (r + pad) ** 2 - (z - z0) ** 2
        return np.sqrt(q) if q > 0 else None
    return Opening(y, shape)


def funnel(y, low, high, z0, z1):
    """Straight sides that lean apart, as in everything that was built to point down."""
    def shape(z, pad):
        if not z0 - pad < z < z1 + pad:
            return None
        return low + (high - low) * np.clip((z - z0) / (z1 - z0), 0, 1) + pad
    return Opening(y, shape, z1)


def fang(y, half, z0, z1):
    """A window like a tooth: flat above, a point below."""
    def shape(z, pad):
        t = (z - z0 + pad * 1.6) / (z1 - z0)
        return None if t <= 0 or z > z1 + pad else half * min(t, 1.) ** .72 + pad
    return Opening(y, shape, z1)


def bowl(y, half, z0, z1):
    """An arch that somebody turned over: round below, flat above."""
    def shape(z, pad):
        if z > z1 + pad or z < z0 - pad:
            return None
        if z >= z0 + half:
            return half + pad
        q = (half + pad) ** 2 - (z0 + half - z) ** 2
        return np.sqrt(q) if q > 0 else None
    return Opening(y, shape, z1)


def masonry(model, rng, stuff, x, z0, z1, holes=(), *, y0=-1180., y1=1180., tall=(56, 84), long=(1.2, 2.2), deep=30., gap=4.4, proud=5., pad=16., fade=(.86, 1.02), gone=0., **how):
    """Courses that are cut to fit the openings, so that no gap is left beside a frame."""
    z, base = z0, z0
    while z < z1 - 6:
        h = min(rng.uniform(*tall), z1 - z)
        if z1 - z - h < tall[0] * .6:
            h = z1 - z
        a, b = z + gap / 2, z + h - gap / 2
        ends = [((y0 - rng.uniform(0, h), ) * 2, None)]
        for o in sorted(holes, key=lambda o: o.y):
            # A flat top cuts a course clean off. The lintel covers what is missing.
            if o.top is not None and (a + b) / 2 > o.top:
                continue
            low, high = (o.span(q if o.top is None else min(q, o.top), pad) for q in (a, b))
            if low is None and high is None and o.span((a + b) / 2, pad) is None:
                continue
            low, high = low or (o.y, o.y), high or (o.y, o.y)
            ends[-1] = (ends[-1][0], (low[0], high[0]))
            ends.append(((low[1], high[1]), None))
        ends[-1] = (ends[-1][0], (y1, y1))
        for (a0, a1), (b0, b1) in ends:
            # Between two openings a course may run to a point, but its sides must not cross.
            if b0 - a0 < 4:
                a0 = b0 = (a0 + b0) / 2
            if b1 - a1 < 4:
                a1 = b1 = (a1 + b1) / 2
            size = (b0 + b1 - a0 - a1) / 2
            if size < 10 or min(b0 - a0, b1 - a1) < 4 and size < 16:
                continue
            w = []
            while sum(w) < size:
                w.append(h * rng.uniform(*long))
            if len(w) > 1 and sum(w) - size > .5 * w[-1]:
                w.pop()
            at = np.concatenate([[0], np.cumsum(w)]) / sum(w) * size
            low, high = (a0 + a1) / 2 + at + rng.normal(0, 1.6, len(at)), (a0 + a1) / 2 + at + rng.normal(0, 1.6, len(at))
            low[0], high[0], low[-1], high[-1] = a0, a1, b0, b1
            for k in range(len(w)):
                if rng.random() < gone:
                    continue
                f = x + rng.normal(0, .5) * proud
                turned = rng.normal(0, .012, 3)
                corners = np.array([(f + d, (q[k] + gap / 2) if s < 0 else (q[k + 1] - gap / 2), zz) for d in (0, deep) for s in (-1, 1) for q, zz in ((low, a), (high, b))])
                mid = corners.mean(0)
                corners[:, 0] += (corners[:, 1] - mid[1]) * turned[0] + (corners[:, 2] - mid[2]) * turned[1]
                mason.hew(model, corners, stuff, rng, wonky=(0, .02, .03), light=fade[0] + (fade[1] - fade[0]) * (mid[2] - base) / max(z1 - z0, 1), **how)
        z += h


def mortar(model, x, holes=(), *, dye=MORTAR, pad=7., low=-6., high=640., edges=(-1180., -744., -248., 248., 744., 1180.)):
    """The dark behind the joints, in five parts. They stand a hair apart in depth, or they would count as one piece."""
    for part, (y0, y1) in enumerate(zip(edges, edges[1:])):
        y, z = np.meshgrid(np.linspace(y0, y1, int((y1 - y0) / 11) + 1), np.linspace(low, high, 58))
        keep = np.ones_like(y, bool)
        for o in holes:
            keep &= ~o.inside(y, z, pad)
        ok = keep[:-1, :-1] & keep[1:, :-1] & keep[:-1, 1:] & keep[1:, 1:]
        i = np.arange(y.size).reshape(y.shape)
        quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1)[ok]
        used, back = np.unique(quads, return_inverse=True)
        at = np.stack([np.full_like(y, x + .6 * (part % 2)), y, z], -1).reshape(-1, 3)[used]
        model.join(np.zeros((0, 3), int), back.reshape(-1, 4), point=at, normal=(-1, 0, 0), dye=np.tile(linear(dye), (len(at), 1)), wear=1., finish=Finish('Stone'), polished=.95)


def stud(model, at, r, stuff, rng, way=45.):
    """A square bolt that stands on its corner."""
    cut(model, Frame(at, roll=way), (0, 0, 0), (4.5, r, r), stuff, rng, bevel=r * .42, inset=0, grain=0, hide=((1, 0, 0),))


def tooth(model, rng, stuff, x, y, z, half, high, deep, **how):
    """A wedge that points at the floor, as everything here does."""
    f = Frame((x, y, z))
    cut(model, f, (deep / 2, 0, high / 2), (deep / 2, half * .30, high / 2), stuff, rng, top=(1, 1 / .30), hide=((1, 0, 0),), bevel=5.5, inset=4, wonky=(0, .03, .02), chips=int(rng.random() < .2), **how)


def crown(model, rng, x, *, y0=-1180., y1=1180., skip=None, stone=STONE, trim=TRIM, beam=True):
    """Architrave, a row of wedges that point down, and the cornice."""
    y = y0
    while y < y1:
        w = rng.uniform(120, 190)
        for z, front, h in ((490, x - 14, 17), (590, x - 30, 19)):
            if not (skip and skip(y + w / 2, z)):
                mason.block(model, (front + 24, y + w / 2, z), (24, w / 2 - 2, h), trim, rng, spin=(0, rng.normal(0, .4), rng.normal(0, .3)), wonky=(0, .01, .04), low=z - 40, high=z + 20)
        y += w
    for i in range(int((y1 - y0) / 86) + 1):
        y = y0 + i * 86 + rng.uniform(-2, 2)
        if not (skip and skip(y, 540)):
            tooth(model, rng, trim, x - 16 + rng.uniform(-3, 3), y, 511, 39, 58, 34)
            mason.block(model, (x + 14, y + 43, 540), (14, 41, 31), stone, rng, hide=((1, 0, 0),), light=.8)


def column(model, rng, at, height=474., r=45., *, stone=STONE, wet=WET, trim=TRIM, band=VERDIGRIS, drums=4, flutes=11, twist=1.1, broken=0., tide=TIDELINE, shells=8):
    """The kingdom's columns are widest above and stand on their narrow end. Their flutes wind like a shell."""
    x, y, z = at
    view = (np.pi * .40, np.pi * 1.60)
    foot, cap = 40., 74.
    span = height - foot - cap
    wide = lambda h: r * (.76 + .30 * (h - foot) / span)
    mason.block(model, (x, y, z + 9), (r * 1.18, r * 1.18, 9), wet, rng, wonky=(0, .01, .03), hide=((1, 0, 0),))
    spun(model, (x, y, z), (0, 0, 1), [(r * .9, 18, 0), (r * 1.02, 21, 1), (r * 1.06, 27, .3), (r * 1.02, 34, 1), (r * .80, 41, 0)], wet, rng, sides=22, arc=view)
    for i in range(drums):
        a, b = foot + span * i / drums, foot + span * (i + 1) / drums
        if broken and i == drums - 1:
            b = a + (b - a) * broken
        rows = [(wide(a) - 6, a + 1, 0), (wide(a) - 1, a + 4, 1), (wide(a), a + 8, .35)]
        rows += [(wide(h), h, 0) for h in np.linspace(a + 13, b - 13, 5)]
        rows += [(wide(b), b - 8, .35), (wide(b) - 1, b - 4, 1), (wide(b) - 6, b - 1, 0)]
        if broken and i == drums - 1:
            rows += [(wide(b) * .5, b + rng.uniform(0, 9), 0), (0, b + 4, 0)]
        stuff = wet if b < tide + 40 else stone
        spun(model, (x + rng.uniform(-1, 1), y + rng.uniform(-1, 1), z), (0, 0, 1), rows, stuff, rng, sides=40, flutes=flutes, deep=4.6, turned=0, twist=twist * (b - a) / span * 2.2, arc=view,
             light=.92 + .1 * i / drums)
    if not broken:
        q = height - cap
        spun(model, (x, y, z + q), (0, 0, 1), [(r * 1.04, 0, 0), (r * 1.12, 3, 1), (r * 1.14, 7, .3), (r * 1.10, 12, 1), (r * 1.08, 14, 0), (r * 1.34, 24, 0), (r * 1.50, 36, .2), (r * 1.50, 45, .8), (r * 1.36, 52, 0)],
             trim, rng, sides=30, arc=view)
        mason.block(model, (x, y, z + height - 11), (r * 1.52, r * 1.52, 10.5), trim, rng, wonky=(0, .01, .04), hide=((1, 0, 0),))
    if band is not None:
        for h in (tide + 12, height - cap - 26) if not broken else (tide + 12,):
            w = wide(h) + 2.6
            spun(model, (x, y, z), (0, 0, 1), [(w - 4, h - 10, 0), (w, h - 8, 1), (w + .6, h - 4, .35), (w + .6, h + 4, .35), (w, h + 8, 1), (w - 4, h + 10, 0)], band, rng, sides=26, arc=view)
    for _ in range(shells):
        a, h = np.pi + rng.normal(0, .8), abs(rng.normal(0, 52)) + 40
        q = np.array([np.cos(a), np.sin(a), 0])
        barnacles(model, rng, [np.array(at) + q * (wide(h) - 2) + (0, 0, h)], [q], size=(4, 8))


def sign(model, rng, at, r, *, ring=VERDIGRIS, arrow=BRONZE, hot=False):
    """An arrow in a ring. The whole place says the same word: down."""
    f = Frame(at)
    a = np.linspace(0, 2 * np.pi, 20, endpoint=False)
    spun(model, at, (-1, 0, 0), [(r * .70, -4, 0), (r * .72, 3, .6), (r * .80, 6, .3), (r * .90, 6, .3), (r, 3, 1), (r, -5, 0)], ring, rng, sides=28)
    plate(model, np.stack([np.cos(a), np.sin(a)], 1) * r * .74, WET, rng, frame=f.then((1, 0, 0)), deep=4, bevel=1, band=2)
    s = r * .56
    stuff = arrow if not hot else Stuff(0x9ff5e4, glow=.6, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0)
    plate(model, [(0, -s), (s * .72, -s * .1), (s * .26, -s * .1), (s * .26, s), (-s * .26, s), (-s * .26, -s * .1), (-s * .72, -s * .1)], stuff, rng, frame=f.then((-5, 0, 0)), deep=6, bevel=min(2., s * .1), band=min(2., s * .08), split=0)


def lantern(model, rng, at, size=1., *, glow=2.4, color=0xffb45a, hook=60.):
    """Our own lamp on a hook. Nothing else down here is warm."""
    x, y, z = at
    s = size
    iron = shell.IRON
    glass = Stuff(color, glow=glow, rough=1, line=0, top=.0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
    spun(model, at, (0, 0, 1), [(2 * s, -13 * s, 0), (7.5 * s, -11 * s, 0), (9 * s, 0, 0), (7 * s, 11 * s, 0), (3 * s, 13 * s, 0)], glass, rng, sides=10)
    for h, r in ((-14, 11.5), (13, 11.5)):
        spun(model, at, (0, 0, 1), [(0, (h - 3) * s, 0), (r * s, (h - 3) * s, .5), (r * s, (h + 2) * s, 1), (r * .5 * s, (h + 4) * s, 0), (0, (h + 4) * s, 0)], shell.BRASS, rng, sides=10)
    spun(model, at, (0, 0, 1), [(9 * s, 17 * s, .5), (3 * s, 27 * s, 0), (0, 28 * s, 0)], iron, rng, sides=10)
    for a in np.linspace(0, 2 * np.pi, 5, endpoint=False) + .3:
        q = np.array([np.cos(a), np.sin(a), 0]) * 10.6 * s
        tube(model, [np.array(at) + q + (0, 0, -13 * s), np.array(at) + q * 1.06, np.array(at) + q + (0, 0, 13 * s)], 1.3 * s, iron, rng, sides=5)
    if hook:
        t = np.linspace(0, 2 * np.pi, 10, endpoint=False)
        tube(model, np.array(at) + np.stack([0 * t, np.cos(t) * 5 * s, np.sin(t) * 5 * s + 32 * s], 1), 1.4 * s, iron, rng, sides=5, closed=True, up=(1, 0, 0))
        chain(model, rng, np.array(at) + (0, 0, 36 * s), np.array(at) + (0, 0, 36 * s + hook), link=9 * s, thick=1.5 * s, stuff=iron)


def chain(model, rng, a, b, *, link=22., thick=3.6, slack=0., stuff=RUST, light=1.):
    """Links of iron, every other one turned."""
    a, b = np.asarray(a, np.float64), np.asarray(b, np.float64)
    line = lambda t: a + (b - a) * t - np.array([0, 0, slack * 4 * t * (1 - t)])
    count = max(2, int(round(np.linalg.norm(b - a) * (1 + 2.6 * (slack / max(np.linalg.norm(b - a), 1)) ** 2) / (link * .74))))
    q = np.linspace(0, 2 * np.pi, 12, endpoint=False)
    for i in range(count):
        t = (i + .5) / count
        way = unit(line(min(t + .01, 1)) - line(max(t - .01, 0)))
        side = np.cross(way, (1, .1, .1))
        side = unit(side if i % 2 else np.cross(way, side))
        long = np.sign(np.cos(q)) * link * .20 + np.cos(q) * link * .30
        ring = line(t) + long[:, None] * way + (np.sin(q) * link * .30)[:, None] * side
        tube(model, ring, thick, stuff, rng, sides=5, closed=True, up=np.cross(way, side), light=light)


def sentry(model, rng, at, *, yaw=0., size=1.42, nod=6., metal=VERDIGRIS, trim=BRONZE, cloth=CLOTH, eyes=0., plinth=True, crest=True, sword=True, shells=9, light=1., roll=0.):
    """A guard who is still at his post: a suit of bronze over a robe of stone, a fan of shell for a crest, his sword pointing where everything points."""
    f = Frame(at, yaw=yaw, roll=roll, size=size)
    how = dict(light=light)
    up = f.way((0, 0, 1))
    ahead = f.way((1, 0, 0))
    base = 0.
    if plinth:
        base = 15.
        spun(model, f((0, 0, 0)), up, [(46, 0, 0), (46, 9, .3), (43, 12, 1), (40, 13.5, .3), (40, 15, 0), (0, 15, 0)], WET, rng, sides=8, turned=np.pi / 8, u=ahead, size=size, **how)
    g = f.then((0, 0, base))
    # The robe falls in folds, like a column.
    rows = [(34, 0, 0), (35, 3, 1), (33.5, 7, .3), (30, 22, 0), (26.5, 42, 0), (23.5, 62, 0), (21, 82, 0), (20, 98, 0)]
    spun(model, g((0, 0, 0)), up, rows, cloth, rng, sides=52, flutes=13, deep=3.6, squash=(.86, 1.), u=ahead, size=size, **how)
    # A long plate hangs in front of it.
    plate(model, [(-9.5, 0), (9.5, 0), (12, -46), (0, -62), (-12, -46)], metal, rng, frame=g.then((-19.5, 0, 88), pitch=-9), deep=3, bevel=1.4, band=2.2, **how)
    spun(model, g((0, 0, 92)), up, [(20, -4, 0), (22.4, -3, 1), (23, 0, .3), (22.4, 3, 1), (20, 4, 0)], trim, rng, sides=22, squash=(.86, 1), u=ahead, size=size, **how)
    # Breastplate: narrow waist, wide shoulders, and a keel in the middle.
    spun(model, g((0, 0, 0)), up, [(18.5, 95, 0), (20, 97, 1), (21, 101, .3), (24.5, 112, 0), (28.5, 124, 0), (29.5, 134, 0), (26, 143, 0), (17, 149, .2), (12, 150, 0)], metal, rng, sides=20, squash=(.74, 1.02), u=ahead, size=size, **how)
    plate(model, [(0, -17), (8, 0), (6, 13), (-6, 13), (-8, 0)], trim, rng, frame=g.then((-23.4, 0, 125), pitch=-3), deep=5, bevel=1.5, band=1.4, split=0, **how)
    for s in (-1, 1):
        # Three shells on each shoulder.
        for k, (r, dy, dz, lean) in enumerate(((13.5, 32, 120, .95), (15.5, 30.5, 128, .75), (17.5, 28, 137, .5))):
            way = g.way((0, s * lean, 1))
            spun(model, g((-1, s * dy, dz)), way, [(r * .98, -5, 0), (r * 1.05, -4, 1), (r, -1.5, .35), (r * .92, 3, 0), (r * .66, 8, 0), (r * .3, 11, 0), (0, 11.8, 0)], metal if k < 2 else trim, rng, sides=16,
                 u=ahead, size=size, **how)
        elbow, hand = np.array([-9., s * 33, 100]), np.array([-27., s * 6, 96])
        tube(model, g(np.array([(-1., s * 32, 124), elbow + (1, 0, 8), elbow])), np.array([8.5, 8, 7.5]) * size, cloth, rng, sides=9, **how)
        way = g.way(hand - elbow)
        long = np.linalg.norm(hand - elbow)
        spun(model, g(elbow), way, [(0, -6, 0), (6, -5, 0), (8.6, -1, .4), (9.4, 1, 1), (8.4, 4, .3), (6.4, long - 8, 0), (7.6, long - 4, 1), (5, long - 2, 0)], metal, rng, sides=12, size=size, **how)
        cut(model, g, hand + (-1.5, 0, 1 + 2.5 * s), (5.5, 6.5, 4.6), cloth if not sword else metal, rng, bevel=1.6 * size, inset=0, grain=0, **how)
    if sword:
        edge = Stuff(0xa3bcb4, 0x8d6a50, line=.6, vary=(3, .02, .03), often=.2, finish=Finish('WornSteel'))
        spun(model, g((-29, 0, 106)), up, [(0, -5, 0), (4, -3.5, 0), (5.4, 0, .6), (4, 3.5, 0), (0, 5, 0)], trim, rng, sides=9, size=size, **how)
        tube(model, g([(-29, 0, 104), (-29, 0, 84)]), 2.5 * size, cloth, rng, sides=7, **how)
        plate(model, [(-21, 2.5), (-19, -2.4), (-5, -4), (5, -4), (19, -2.4), (21, 2.5), (5, 3), (-5, 3)], trim, rng, frame=g.then((-32, 0, 83)), deep=6, bevel=1.3, band=1, split=0, **how)
        for s in (-1, 1):
            # Two bevels meet in a ridge, so that the blade catches the light on one side.
            blade = np.array([(-31.5, 0, 80), (-31.5, 0, 14), (-30, 0, 1), (-29, s * 5, 12), (-29, s * 7, 80)])
            n = np.cross(blade[1] - blade[0], blade[4] - blade[0])
            n = n * -np.sign(n[0])
            emit(model, g(blade), np.tile(g.way(n), (5, 1)), [(0, 1, 3, 4)], edge, rng, tris=[(1, 2, 3)], edge=[1, 1, 1, .3, .3], **how)
    # The helm leans forward: he looks at the floor.
    h = g.then((-2, 0, 147), pitch=nod)
    top = h.way((0, 0, 1))
    look = h.way((1, 0, 0))
    spun(model, h((0, 0, 0)), top, [(15, -2, 0), (16.5, 0, 1), (15, 4, .3), (11.5, 7, 0)], trim, rng, sides=16, squash=(.86, 1.05), u=look, size=size, **how)
    spun(model, h((0, 0, 0)), top, [(9, 5, 0), (12, 8, 1), (12.6, 11, .3), (13.6, 21, 0), (13.2, 30, 0), (10.6, 38, 0), (6, 43, 0), (0, 45, 0)], metal, rng, sides=12, squash=(1.05, .92), u=look, size=size, **how)
    # A brow and a nose guard. The rest of the face is dark.
    plate(model, [(-11, 4), (-2.6, .4), (-1.9, -13), (0, -16), (1.9, -13), (2.6, .4), (11, 4), (10, 9), (0, 6.6), (-10, 9)], trim, rng, frame=h.then((-15.4, 0, 24)), deep=5, bevel=1., band=.8, split=0, **how)
    slit = BLACK if not eyes else Stuff(0x7df0dc, glow=eyes, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0)
    for s in (-1, 1):
        cut(model, h, (-13.4, s * 5.4, 21.4), (1.2, 4.2, 2.6), BLACK, rng, bevel=0, inset=0, grain=0, spin=(-s * 20, 0, s * 14))
        if eyes:
            cut(model, h, (-14.7, s * 5.0, 21.2), (.5, 2.4, .8), slit, rng, bevel=0, inset=0, grain=0, spin=(-s * 20, 0, s * 14))
    if crest:
        # A fan of shell from ear to ear.
        lobes = 9
        rim, inner = [], []
        for k in range(lobes):
            a0, a1 = [np.pi * (.06 + .88 * q / lobes) for q in (k, k + 1)]
            for q in np.linspace(0, 1, 4)[:-1] if k < lobes - 1 else np.linspace(0, 1, 4):
                a = a0 + (a1 - a0) * q
                r = 24.5 + 3.4 * np.sin(np.pi * q) ** .7 + 3 * np.sin(np.pi * (k + q) / lobes)
                rim.append((np.cos(a) * r, 24 + np.sin(a) * r))
        inner = [(np.cos(a) * 9, 26 + np.sin(a) * 9) for a in np.linspace(np.pi * .94, np.pi * .06, 7)]
        plate(model, rim + inner, trim.finished(Finish('Bone')), rng, frame=h.then((1, 0, 0)), deep=3.4, bevel=1.1, band=1.6, split=0, back=True, **how)
        for k in range(lobes + 1):
            a = np.pi * (.06 + .88 * k / lobes)
            q = np.array([np.cos(a), np.sin(a)])
            tube(model, h([(-.6, *(q * 10 + (0, 25))), (-.9, *(q * 25.5 + (0, 24)))]), np.array([1.5, .8]) * size, metal, rng, sides=5, **how)
    if shells:
        spots, ways = [], []
        for _ in range(shells):
            a, z = np.pi + rng.normal(0, .9), base + abs(rng.normal(0, 26)) + 4
            q = np.array([np.cos(a), np.sin(a), .1])
            r = np.interp(z - base, [0, 22, 62, 98], [33, 29, 23, 20])
            spots.append(f(q * (r, r, 0) + (0, 0, z)))
            ways.append(f.way(q))
        barnacles(model, rng, spots, ways, size=(3.2, 6.5))


def portal(model, rng, y, half, spring, *, x=534., band=48., deep=60., stuff=TRIM, key=True, foot=0., gap=3.4, proud=0., **how):
    """A round arch of few, large stones, and quoins down to the floor."""
    how = {'wonky': (0, .015, .015), **how}
    count = max(3, int(round(half * np.pi / 2 / 46)))
    lock = .42 * band / half if key else 0.
    for side in (-1, 1):
        a = np.linspace(0, np.pi / 2 - lock, count + 1)
        a[1:-1] += rng.normal(0, .012, count - 1)
        for a0, a1 in zip(a, a[1:]):
            out, f = half + band * rng.uniform(.94, 1.08), x - proud + rng.uniform(-2.5, 2.5)
            # The wedge stays a wedge: its joints point at the middle of the arch.
            low, high = (a0, a1) if side < 0 else (a1, a0)
            corners = [(f + d, y + side * np.cos(q) * r + side * s * np.sin(q) * gap / 2, spring + np.sin(q) * r - s * np.cos(q) * gap / 2)
                       for d in (0, deep) for q, s in ((low, 1 if low == a1 else -1), (high, 1 if high == a1 else -1)) for r in (half, out)]
            mason.hew(model, corners, stuff, rng, chips=0, low=spring - 20, high=spring + half + band, **how)
        z = foot
        while z < spring - 1:
            h = min(rng.uniform(46, 70), spring - z)
            h = spring - z if spring - z - h < 28 else h
            w = band * rng.choice([.92, 1.22]) * rng.uniform(.95, 1.05)
            mason.block(model, (x - proud + deep / 2 + rng.uniform(-2, 2), y + side * (half + w / 2), z + h / 2), (deep / 2, w / 2 - gap / 2, h / 2 - gap / 2), stuff, rng, chips=int(rng.random() < .25), bite=(.14, .22), **how)
            z += h
    if key:
        top, w = spring + half, half * np.sin(lock) - gap / 2
        corners = [(px, y + s * q, zz) for px in (x - proud - 9, x + deep) for s in (-1, 1) for zz, q in ((top - 5, w), (top + band * 1.32, w * 1.5))]
        mason.hew(model, corners, stuff, rng, chips=0, **how)


def surround(model, rng, line, band, *, x=534., deep=60., long=58., stuff=TRIM, gap=3.4, side=1, lift=0., **how):
    """Stones along the edge of any opening. The line is its edge as (y, z), and the stones stand on one side of it."""
    how = {'wonky': (0, .015, .015), 'chips': 0, **how}
    line = np.asarray(line, np.float64)
    at = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    count = max(1, int(round(at[-1] / long)))
    q = np.linspace(0, at[-1], count + 1)
    q[1:-1] += rng.normal(0, .06, count - 1) * long
    get = lambda s: np.array([np.interp(s, at, line[:, k]) for k in (0, 1)])

    def out(s):
        d = get(min(s + 6, at[-1])) - get(max(s - 6, 0))
        return np.array([d[1], -d[0]]) / np.linalg.norm(d) * side
    for a, b in zip(q, q[1:]):
        w, f = band * rng.uniform(.95, 1.07), x - lift + rng.uniform(-2.5, 2.5)
        corners = []
        for d in (0, deep):
            for s, t in ((a, 1), (b, -1)):
                p, n = get(s), out(s)
                along = np.array([-n[1], n[0]]) * side
                corners += [(f + d, *(p + along * t * gap / 2)), (f + d, *(p + along * t * gap / 2 + n * w))]
        mason.hew(model, corners, stuff, rng, low=line[:, 1].min() - 60, high=line[:, 1].max() + 60, **how)


def lintel(model, rng, y, half, z, *, high=62., x=528., deep=66., count=5, stuff=TRIM, spread=.16, gap=3.6, **how):
    """A flat arch: wedges that hold each other up."""
    how = {'wonky': (0, .01, .02), 'chips': 0, **how}
    e = np.linspace(-half, half, count + 1)
    for k in range(count):
        a, b = e[k] + gap / 2, e[k + 1] - gap / 2
        more = high * (1.16 if k == count // 2 else rng.uniform(.96, 1.03))
        front = x - (8 if k == count // 2 else rng.uniform(-2, 2))
        lean = lambda q: q * (1 + spread * high / max(half, 1))
        mason.hew(model, [(front + d, y + q, zz) for d in (0, deep) for lo, hi in ((a, lean(a)), (b, lean(b))) for q, zz in ((lo, z), (hi, z + more))], stuff, rng, low=z - 40, high=z + high, **how)


def sight(y, z, x, eye=(-2603., 70., 707.)):
    """What lies at depth x behind the point (y, z) of the back wall."""
    t = (x - eye[0]) / (560 - eye[0])
    return eye[1] + (y - eye[1]) * t, eye[2] + (z - eye[2]) * t


def fringe(model, rng, *, weed=True, links=True, rock=ROCK):
    """What hangs into the picture from the cut above: dark, near and quiet."""
    for y in (-1000, -700, -530, 610, 760, 930):
        mason.rock(model, (-246, y + rng.uniform(-20, 20), 652), (30, rng.uniform(34, 74), rng.uniform(18, 40)), rock, rng, cuts=9, hide=((1, 0, 0), (0, 0, 1)), light=.55)
    if weed:
        for y, count in ((-900, 4), (-655, 4), (-478, 5), (560, 5), (712, 4), (985, 4)):
            for _ in range(count):
                kelp(model, rng, (-268 + rng.uniform(-14, 14), y + rng.uniform(-34, 34), 652), rng.uniform(70, 175), wide=rng.uniform(8, 13), hang=True, sway=.10, light=.30)
    if links:
        for y, long in ((-566, 190), (655, 150)):
            chain(model, rng, (-258, y, 660), (-258, y + 6, 660 - long), link=26, thick=4, light=.45)


def base(layer, rng, holes, *, tide=TIDELINE, line=TIDE, **ground):
    """Floor, shaft and wall of a hall in the Reach."""
    hall = Model(f'DeepHall{layer:02d}')
    shell.floor(hall, rng, SLAB, ROCK, soil=SOIL, row=(84, 124), **ground)
    shell.well(hall, rng, RIM, STONE)
    masonry(hall, rng, WET, 532, 0, tide - 10, holes, tall=(54, 66), long=(1.3, 2.3), bevel=7, deep=38)
    masonry(hall, rng, line, 526, tide - 10, tide + 14, holes, tall=(24, 25), long=(3.2, 6), bevel=4, inset=0, deep=44)
    masonry(hall, rng, STONE, 542, tide + 14, 474, holes, tall=(66, 92), long=(1.0, 1.9))
    mortar(hall, 574, holes)
    return hall


def backdrop(model, *, x=2720., low=-40., high=940., middle=560., wide=420., dark=0x0f3a3e, light=0xc9f6e6, glow=.55, rise=420., base=.14, seed=2):
    """The end of the far room: light from above the water, strongest in one place."""
    y, z = np.meshgrid(np.linspace(-2500, 2700, 90), np.linspace(low, high, 40))
    t = base + .95 * np.exp(-((y - middle) / wide) ** 2 - ((z - rise) / 330) ** 2) + .16 * np.clip(z / 700, 0, 1)
    t = np.clip(t + .05 * np.round(3 * noise.fbm(np.stack([y.ravel() * .002, z.ravel() * .0035, 0 * z.ravel()], 1), 2, seed)).reshape(y.shape) / 3, 0, 1)
    dye = mix(np.broadcast_to(linear(dark), (*y.shape, 3)), np.broadcast_to(linear(light), (*y.shape, 3)), t)
    props.sheet(model, np.stack([np.full_like(y, x), y, z], -1), dye=dye, glow=glow, wear=0, rough=1)


def depth(model, x, y0, y1, *, low=-420., high=640., middle=(0, 0), wide=300., tall=300., dark=0x0f3f43, light=0xa8efe0, glow=1., base=.05, bend=0., beams=.2, seed=1):
    """A piece of lit water far away: bright in one place, with broad beams from above."""
    y, z = np.meshgrid(np.linspace(y0, y1, max(8, int((y1 - y0) / 34))), np.linspace(low, high, 34))
    q = y + (z - 700) * .28
    shafts = np.clip(noise.value(np.stack([q.ravel() * .009, 0 * q.ravel() + seed, 0 * q.ravel()], 1), seed).reshape(y.shape), 0, 1)
    t = np.clip(base + np.exp(-((y - middle[0]) / wide) ** 2 - ((z - middle[1]) / tall) ** 2) * .95 + beams * shafts * np.clip((z + 300) / 900, 0, 1), 0, 1)
    dye = mix(np.broadcast_to(linear(dark), (*y.shape, 3)), np.broadcast_to(linear(light), (*y.shape, 3)), t)
    half = (y1 - y0) / 2
    props.sheet(model, np.stack([x - bend * ((y - y0 - half) / half) ** 2, y, z], -1), dye=dye, glow=glow, wear=0, rough=1)


def pillar(model, rng, at, r, height, stuff, *, sides=20, foot=True):
    """A column of a far room. Narrow below, wide above."""
    x, y, z = at
    view = (np.pi * .40, np.pi * 1.60)
    rows = [(r * .74, 0, 0), (r * .76, 4, 0)] + [(r * (.74 + .34 * t), height * .86 * t, 0) for t in np.linspace(.08, .97, 6)]
    rows += [(r * 1.10, height * .85, .4), (r * 1.22, height * .855, 1), (r * 1.22, height * .875, 1), (r * 1.10, height * .88, .3), (r * 1.55, height * .93, 0), (r * 1.62, height * .96, .8), (r * 1.4, height * .985, 0)]
    spun(model, (x, y, z), (0, 0, 1), rows, stuff, rng, sides=sides, arc=view, flutes=9, deep=r * .08, twist=1.6)
    mason.block(model, (x, y, z + height), (r * 1.7, r * 1.7, r * .34), stuff, rng, grain=0, hide=((1, 0, 0),), bevel=5)


# ── Layer 13: the inner gate ───────────────────────────────────────────────

def flooded_gate(model, rng, y, half, spring):
    """Rusted bars as thick as an arm, in a frame of three steps. The sea stands behind them."""
    for k, (x, less, band) in enumerate(((534, 0, 50), (584, 13, 34), (630, 26, 30))):
        portal(model, rng, y, half - less, spring, x=x, band=band, deep=52, stuff=(TRIM, STONE, WET)[k], key=k == 0, bevel=5.5 - k)
    # Seven bars, and straps that carry them. The lock hangs low, where the water would stand.
    inner, x, n = half - 27, 612., 7
    spots = [-inner + 13 + i * (2 * inner - 26) / (n - 1) for i in range(n)]
    for i, a in enumerate(spots):
        high = spring + np.sqrt(max(inner ** 2 - a * a, 0)) + 6
        wide = 10. if i in (0, 3, 6) else 7.8
        mason.block(model, (x + rng.uniform(-1.5, 1.5), y + a, high / 2), (wide * .8, wide, high / 2), RUST, rng, chips=0, bevel=3.2, inset=0, wonky=(0, .07, 0), grain=30, hide=())
    for z, h in ((44, 12), (138, 11), (spring + 34, 10)):
        w = np.sqrt(max(inner ** 2 - max(z - spring, 0) ** 2, 0))
        for s in (-1, 1):
            mason.block(model, (x - 9, y + s * w / 2, z + rng.uniform(-1, 1)), (5, w / 2 - 2, h), RUST, rng, chips=0, bevel=3.4, inset=0, wonky=(0, .02, .07), hide=((1, 0, 0),))
        for a in spots:
            if abs(a) < w - 6:
                stud(model, (x - 15, y + a, z), 6.4, BRONZE, rng)
    at = (x - 26, y, 138)
    spun(model, at, (-1, 0, 0), [(56, -14, 0), (56, -3, .3), (51.5, 4, 1), (45, 6, .3), (42, 2, 0), (0, 2, 0)], RUST, rng, sides=28)
    for a in np.linspace(0, 2 * np.pi, 8, endpoint=False) + np.pi / 8:
        stud(model, (at[0] - 6, y + np.cos(a) * 49, at[2] + np.sin(a) * 49), 3.8, BRONZE, rng, 45 - np.degrees(a))
    s = 34.
    plate(model, [(0, -s), (s * .78, -s * .05), (s * .30, -s * .05), (s * .30, s * .92), (-s * .30, s * .92), (-s * .30, -s * .05), (-s * .78, -s * .05)], VERDIGRIS, rng, frame=Frame((at[0] - 9, y, at[2])), deep=9, bevel=3, band=4)


def drowned_hall(rng, layer, level=-150.):
    """A nave that filled up long ago. Its light comes from the sea at the far end."""
    made = Model(f'DeepFar{layer:02d}')
    grey = Stuff(0x3f5452, 0x4d5b50, vary=(4, .02, .03), finish=Finish('Stone'))
    pale = Stuff(0x5a746f, vary=(3, .02, .02), finish=Finish('Stone'))
    end = 2560.
    middle = sight(387, 0, end)[0]
    backdrop(made, x=2700, low=-420, middle=middle, wide=230, rise=60, glow=2.0, base=.06)
    sea(made, 1000, 2690, 30, 2300, level, near=0x0f3639, away=0x3f8f88, glow=.05, waves=1.3)
    # Wide steps go down from the gate until the water covers them.
    for i in range(11):
        for y0, y1 in ((40, 330), (330, 640), (640, 1000), (1000, 1500)):
            mason.block(made, (690 + i * 40, (y0 + y1) / 2 + rng.uniform(-14, 14), -12 - i * 15), (24, (y1 - y0) / 2 - 2, 11), grey, rng, grain=60, hide=((1, 0, 0), (0, 0, -1)))
    # The rows draw together, as they do on a stage, and make the hall look twice as deep.
    for x, spread, r in ((1010, 176, 44), (1330, 158, 39), (1700, 137, 34), (2110, 114, 29)):
        m = sight(387, 0, x)[0]
        for s in (-1, 1):
            for k in range(3):
                q = spread + k * 3.4 * r * (1.6 + .5 * k)
                pillar(made, rng, (x, m + s * q, level - 30), r, 660, grey if x < 1500 else pale)
    # The gate at the far end is open to the sea.
    door = [gate(middle, 84, 34)]
    masonry(made, rng, pale, end, level - 40, 420, door, y0=middle - 1300, y1=middle + 1300, tall=(70, 110), grain=0, inset=8)
    portal(made, rng, middle, 84, 34, x=end - 10, band=44, stuff=pale, grain=0, foot=level - 40)
    # Somebody of stone stands before it, up to the belt in the water.
    armour = grey.finished(Finish('Bronze'))
    sentry(made, rng, (2380, sight(387, 0, 2380)[0], level - 90), size=1.12, shells=0, plinth=False, metal=armour, trim=armour, cloth=grey, light=.6)
    # A wall keeps the sea from the dry side, where the watch still stands in its rows.
    for i in range(8):
        mason.block(made, (700 + i * 270, -20 - i * 14, 120), (134, 30, 460), WET, rng, grain=0, hide=((0, 0, -1),))
    mason.paving(made, rng, Stuff(0x2e4043, finish=Finish('Stone'), polished=.35), 640, 2500, -1900, -30, row=(170, 240), grain=0, inset=8)
    m = sight(-336, 0, end)[0]
    masonry(made, rng, pale, end, 0, 520, [gate(m, 100, 190)], y0=-1900, y1=-40, tall=(80, 120), grain=0, inset=8)
    portal(made, rng, m, 100, 190, x=end - 10, band=44, stuff=pale, grain=0)
    for x, spread, size in ((930, 138, 1.45), (1330, 132, 1.3), (1800, 124, 1.15)):
        m = sight(-336, 0, x)[0]
        for s in (-1, 1):
            sentry(made, rng, (x, m + s * spread, 0), yaw=s * 24, size=size, shells=0, light=.9)
            pillar(made, rng, (x + 170, m + s * (spread + 92), 0), 36, 560, pale)
    return made


def layer13(rng):
    doors = [gate(-1085, 120, 250), gate(-336, 112, 268), gate(387, 172, 214), gate(1080, 104, 236)]
    hall = base(13, rng, doors)
    for y, half, spring in ((-1085, 120, 250), (-336, 112, 268), (1080, 104, 236)):
        portal(hall, rng, y, half, spring)
    flooded_gate(hall, rng, 387, 172, 214)
    crown(hall, rng, 540)
    for y in (-890, -560, -121, 172, 640, 905):
        column(hall, rng, (482, y, 0))
    for y in (-725, 772):
        sign(hall, rng, (520, y, 350), 46)
    sentry(hall, rng, (440, -336, 0), yaw=-10, size=1.72, eyes=.8)
    for y, r in ((-20, 0), (-448, 34), (-214, 26), (568, 40), (232, 30)):
        if r:
            coral(hall, rng, (468, y, 0), r * 1.5, arms=4)
    pool(hall, rng, (478, 392), 48, 150, seed=1)
    weeds(hall, rng, ((500, 588, 4, 150), (500, -497, 3, 120), (508, -180, 2, 90), (500, 760, 5, 170), (500, -800, 4, 160)))
    fringe(hall, rng)
    return hall, drowned_hall(rng, 13)


# ── Layer 14: the first seal ───────────────────────────────────────────────

# Twelve signs, each no more than two shapes in a box of one by one.
SIGNS = (
    [[(0, -.5), (.38, 0), (.14, 0), (.14, .5), (-.14, .5), (-.14, 0), (-.38, 0)]],
    [[(0, .5), (.30, -.02), (.26, -.32), (0, -.5), (-.26, -.32), (-.30, -.02)]],
    [[(-.5, .10), (-.25, .42), (0, .10), (.25, .42), (.5, .10), (.5, -.12), (.25, .18), (0, -.12), (-.25, .18), (-.5, -.12)], [(-.4, -.24), (.4, -.24), (.4, -.42), (-.4, -.42)]],
    [[(-.09, -.5), (.09, -.5), (.09, -.02), (.42, .10), (.42, .5), (.26, .5), (.26, .20), (.09, .16), (.09, .5), (-.09, .5), (-.09, .16), (-.26, .20), (-.26, .5), (-.42, .5), (-.42, .10), (-.09, -.02)]],
    [[(-.5, 0), (-.2, .28), (.18, .16), (.5, .34), (.36, 0), (.5, -.34), (.18, -.16), (-.2, -.28)]],
    [[(-.45, -.34), (.45, -.34), (.5, .40), (.22, .06), (0, .46), (-.22, .06), (-.5, .40)]],
    [[(-.5, 0), (-.2, .26), (.2, .26), (.5, 0), (.2, -.26), (-.2, -.26)]],
    [[(-.10, -.5), (.10, -.5), (.10, -.36), (.30, -.36), (.30, -.18), (.10, -.18), (.10, .10), (.28, .26), (.16, .5), (-.16, .5), (-.28, .26), (-.10, .10)]],
    [[(-.34, -.5), (.34, -.5), (.24, .16), (.40, .16), (.40, .5), (-.40, .5), (-.40, .16), (-.24, .16)]],
    [[(-.12, -.5), (.12, -.5), (.5, .12), (.30, .40), (0, .5), (-.30, .40), (-.5, .12)]],
    [[(-.12, .5), (.12, .5), (.12, -.10), (.36, -.10), (.36, .12), (.5, .12), (.34, -.40), (0, -.5), (-.34, -.40), (-.5, .12), (-.36, .12), (-.36, -.10), (-.12, -.10)]],
    [[(0, .5), (.16, .14), (.5, 0), (.16, -.14), (0, -.5), (-.16, -.14), (-.5, 0), (-.16, .14)]])
FIRE = Stuff(0x86f7e2, glow=2.4, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)


def glyph(model, rng, number, frame, size, stuff, deep=5.):
    for shape in SIGNS[number % 12]:
        plate(model, np.array(shape) * size, stuff, rng, frame=frame, deep=deep, bevel=min(1.8, size * .045), band=min(1.6, size * .04), split=0)


def dial(model, rng, y, z, burning=(2, 7)):
    """Three rings of stone, one behind the other. What lies beyond shines through the gaps between them."""
    x = 540.
    wheel(model, rng, TRIM, (x - 18, y, z), 206, 258, 74, 17, start=.1, uneven=.10, chips=0, bevel=6)
    wheel(model, rng, WET, (x + 46, y, z), 200, 224, 50, 13, start=.3, chips=0)
    # Four clamps hold it in the wall.
    for a in (45, 135, 225, 315):
        f = Frame((x - 26, y, z), roll=a)
        cut(model, f, (16, 250, 0), (18, 34, 21), VERDIGRIS, rng, bevel=5, inset=5, grain=20)
        cut(model, f, (6, 214, 0), (12, 12, 14), VERDIGRIS, rng, bevel=4, inset=0, grain=0)
        stud(model, f((-4, 262, 0)), 8, BRONZE, rng, a + 45)
    # The outer ring carries the signs. One of its stones has fallen out of it.
    n, start = 12, .06
    wheel(model, rng, STONE, (x + 2, y, z), 144, 197, 46, n, start=start, gap=6, chips=0, skip=(4,), bevel=5)
    for i in range(n):
        if i == 4:
            continue
        a = start + 2 * np.pi * (i + .5) / n
        at = (x - 2, y + np.cos(a) * 170, z + np.sin(a) * 170)
        glyph(model, rng, i, Frame(at, roll=np.degrees(a) - 90), 40 if i in burning else 35, FIRE if i in burning else BRONZE, 7 if i in burning else 5)
    # The middle one is bronze, with teeth that grip the others.
    wheel(model, rng, VERDIGRIS, (x + 34, y, z), 96, 135, 34, 10, start=.4, gap=2.5, chips=0, bevel=4, inset=4)
    for i in range(10):
        a = .4 + 2 * np.pi * i / 10
        f = Frame((x + 28, y, z), roll=np.degrees(a))
        cut(model, f, (8, 119, 0), (10, 27, 6), BRONZE, rng, bevel=2.5, inset=0, grain=0)
    # The inner one is stone again and stands proud of both.
    wheel(model, rng, TRIM, (x + 8, y, z), 50, 88, 60, 7, start=.2, gap=4, chips=0, bevel=5)
    spun(model, (x + 14, y, z), (-1, 0, 0), [(46, -50, 0), (46, 4, .3), (42, 9, 1), (36, 11, .3), (33, 8, 0), (0, 8, 0)], VERDIGRIS, rng, sides=26)
    glyph(model, rng, 0, Frame((x + 2, y, z)), 46, BRONZE, 7)
    # Arms behind it all, dark against the light.
    for a in (20, 80, 140):
        f = Frame((x + 92, y, z), roll=a)
        cut(model, f, (8, 0, 0), (7, 204, 9), WET, rng, bevel=3, inset=0)


def amphora(model, rng, at, high, *, lean=0., stuff=None, turned=0.):
    """A jar for a long time: oil, corn, or what nobody was meant to find."""
    clay = stuff or (Stuff(0x7a5a46, 0x6b6a58, vary=(6, .05, .06), often=.3, line=.34, finish=Finish('Stone')) if rng.random() < .7 else Stuff(0x566a66, vary=(5, .04, .05), line=.3, finish=Finish('Stone')))
    f = Frame(at, roll=lean, yaw=turned, size=high / 100)
    up, u = f.way((0, 0, 1)), f.way((1, 0, 0))
    rows = [(0, 0, 0), (9, 0, 0), (11, 2, 1), (10, 5, .3), (16, 18, 0), (24, 36, 0), (28, 52, 0), (28.5, 56, .8), (28, 60, .2), (24, 72, 0), (14, 82, 0), (10, 87, .3), (10, 93, 0), (14, 96, .4), (14.5, 99, 1), (10, 100, 0), (8, 94, 0), (0, 90, 0)]
    spun(model, f((0, 0, 0)), up, rows, clay, rng, sides=18, u=u, size=f.size)
    for s in (-1, 1):
        tube(model, f([(0, s * 11, 92), (0, s * 22, 92), (0, s * 27, 84), (0, s * 24, 72)]), 2.6 * f.size, clay, rng, sides=6)


def seal_hall(rng):
    """Behind the first wall stand more of them, one in the eye of the other, down to the water that they hold back."""
    made = Model('DeepFar14')
    tones = [
        Stuff(0x2c4446, 0x34443f, vary=(4, .02, .03), finish=Finish('Stone')),
        Stuff(0x3d5a5a, vary=(3, .02, .02), finish=Finish('Stone')),
        Stuff(0x567a76, vary=(3, .02, .02), finish=Finish('Stone')),
        Stuff(0x79a59d, vary=(2, .02, .02), finish=Finish('Stone')),
    ]
    # Each stands lower than the last. A viewer who looks down on them sees their eyes in one line.
    for y0, z0, r0 in ((-402, 160, 1.), (1080, 178, 1.1), (-1010, 178, 1.1)):
        for k, (x, r) in enumerate(((880, 112), (1240, 96), (1680, 80), (2200, 64))):
            y, z = sight(y0, z0, x)
            r *= r0
            tone = tones[min(k, 3)]
            trim = Stuff((0x6f9a92, 0x7fb0a6, 0x93c8bc, 0xaee0d2)[k], glow=(.10, .17, .28, .44)[k], vary=(3, .02, .05), finish=Finish('Stone'))
            half = 190 + 70 * k
            low = z - 330 - 40 * k
            low = max(low, -40) if x < 700 else low
            masonry(made, rng, tone, x, low, z + 460, [eye(y, z, r)], y0=y - half - 60, y1=y + half + 60, tall=(56, 84) if y0 == -402 else (78, 108), grain=0, inset=7)
            wheel(made, rng, trim, (x - 16, y, z), r - 5, r + 34, 44, 13, chips=0, grain=0, inset=6, start=.1 * k)
            for a in (45, 135, 225, 315):
                f = Frame((x - 24, y, z), roll=a)
                cut(made, f, (10, r + 34, 0), (12, 20, 13), VERDIGRIS if k < 2 else trim.finished(Finish('Bronze')), rng, bevel=4, inset=4, grain=0)
        # The last eye is open, and its guard has not left it.
        y, z = sight(y0, z0 - 26, 2300)
        armour = tones[0].finished(Finish('Bronze'))
        sentry(made, rng, (2300, y + 12, z - 74), size=.62, shells=0, metal=armour, trim=armour, cloth=tones[0], light=.4)
        y, z = sight(y0, z0, 2420)
        a, r = np.meshgrid(np.linspace(0, 2 * np.pi, 41), np.linspace(1, 190, 10))
        t = np.clip(1.15 - r / 150, 0, 1)
        dye = mix(np.broadcast_to(linear(0x3fa79c), (*a.shape, 3)), np.broadcast_to(linear(0xb4efe0), (*a.shape, 3)), t)
        props.sheet(made, np.stack([np.full_like(a, 2420.), y + np.cos(a) * r, z + np.sin(a) * r], -1), dye=dye, glow=1.35, rough=1, wear=0)
    backdrop(made, x=2700, low=-600, middle=sight(-402, 0, 2700)[0], wide=500, rise=260, glow=.7, base=.10)
    # Deep water behind the dial. Nobody sees more of it than thin arcs.
    a, r = np.meshgrid(np.linspace(0, 2 * np.pi, 49), np.linspace(1, 245, 12))
    t = np.clip(1. - r / 170, 0, 1) ** 1.3
    dye = mix(np.broadcast_to(linear(0x1f8f88), (*a.shape, 3)), np.broadcast_to(linear(0xb8ffee), (*a.shape, 3)), t)
    props.sheet(made, np.stack([np.full_like(a, 720.), 400 + np.cos(a) * r, 236 + np.sin(a) * r], -1), dye=dye, glow=1.25, rough=1, wear=0)
    return made


def layer14(rng):
    ring = eye(387, 250, 200)
    vault, side = gate(-402, 128, 118), [gate(-1010, 130, 230), gate(1080, 116, 220)]
    slits = [gate(y, 21, 368, 306) for y in (-478, -402, -326)]
    hall = base(14, rng, [ring, vault, *side, *slits])
    dial(hall, rng, 387, 250)
    portal(hall, rng, -402, 128, 118, band=56)
    for o in side:
        portal(hall, rng, o.y, o.shape(0, 0), 230 if o.y < 0 else 220)
    for o in slits:
        portal(hall, rng, o.y, 21, 368, band=26, deep=46, x=538, key=False, foot=306)
    mason.block(hall, (548, -402, 295), (26, 128, 10), TRIM, rng)
    crown(hall, rng, 540)
    for y in (-850, -566, 76, 690, 915):
        column(hall, rng, (482, y, 0))
    sentry(hall, rng, (452, -196, 0), yaw=-42, size=1.62, eyes=.7)
    # What the last people here put away.
    for x, y, high, lean in ((520, -470, 128, 0), (500, -418, 104, 0), (545, -384, 140, 0), (505, -345, 96, 0), (560, -326, 122, 0), (560, -436, 118, 0)):
        amphora(hall, rng, (x, y, 0), high, lean=lean, turned=rng.uniform(-40, 40))
    amphora(hall, rng, (440, -512, 22), 92, lean=78, turned=20)
    for y, r in ((-560, 46), (640, 60)):
        coral(hall, rng, (452, y, 0), r, arms=4)
    # The stone that fell out of the ring lies where it fell.
    f = Frame((420, 556, 30), yaw=24, pitch=-38, roll=14)
    cut(hall, f, (22, 0, 0), (22, 42, 25), STONE, rng, bevel=5, top=(1, 1.16))
    glyph(hall, rng, 4, f.then((-1, 0, 0)), 36, BRONZE)
    weeds(hall, rng, ((500, 642, 4, 130), (505, -620, 4, 150), (500, 770, 4, 170)))
    fringe(hall, rng)
    return hall, seal_hall(rng)


# ── Layer 15: water that holds still ───────────────────────────────────────

def ribbon(model, line, wide, dye, *, glow=0., light=1., turned=0., tip=.15, rough=.6, finish=None):
    """Cloth, hair or a leaf that floats: a strip along points, widest near its middle."""
    line = np.asarray(line, np.float64)
    m = len(line)
    v = np.linspace(0, 1, m)
    way = np.gradient(line, axis=0)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    side = np.cross(way, (1., 0, 0))
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
    side = side * np.cos(turned) + np.array([1., 0, 0]) * np.sin(turned)
    w = wide * np.clip(1 - np.abs(v * 1.15 - .38) ** 1.7 * 1.5, tip, 1)
    u = np.linspace(-1, 1, 4)
    at = line[:, None] + side[:, None] * (w[:, None] * u)[..., None] + np.array([1., 0, 0]) * (np.abs(u)[None, :] * w[:, None] * .3)[..., None]
    tone = np.asarray(linear(dye))[None, None] * (.8 + .5 * np.abs(u)[None, :, None]) * (1.1 - .4 * v[:, None, None]) * light
    props.sheet(model, at, dye=tone, glow=glow, rough=rough, thick=1.2, finish=finish)


def drowned(model, rng, at, size, *, robe, skin, hair, trim=0x8f4a34, yaw=0., lean=0., glow=0., fine=2.6, arms=((-35, 44, -64, 58), (35, 50, 62, 74)), drift=1., light=1.):
    """Somebody who hangs in the water as if it had stopped with them. The robe still falls and the hair still floats."""
    paints = {
        0: Paint(*robe, glow=glow, jitter=.03, edge=.35, finish=Fabric('WashedLinen')),
        1: Paint(*skin, glow=glow + .13, jitter=.02, edge=.3, finish=Finish('Skin')),
        2: Paint(trim, trim, trim, glow=glow, jitter=.02, edge=.5, finish=Fabric('Satin', axis='y')),
        3: Paint(hair, hair, skin[0], glow=glow, jitter=.02, edge=.3, finish=Finish('Fur', axis='y')),
    }
    f = Frame(at, yaw=yaw, roll=lean, size=size)
    reach = 142 * size
    c = Clay(np.asarray(at) - reach, np.asarray(at) + reach, fine * max(size, .7))

    def limb(a, b, ra, rb, part=0, melt=4.):
        a, b, ra, rb = f(a), f(b), ra * size, rb * size
        c.add(lambda p: capsule(p, a, b, ra, rb), np.minimum(a, b) - max(ra, rb), np.maximum(a, b) + max(ra, rb), part * 1000, melt * size)
    limb((0, 0, 0), (-2, 1, 34), 12, 14)
    limb((-2, -13, 41), (-2, 13, 41), 8, 8)
    # The robe opens like a bell, and wide folds end in one soft line.
    limb((0, 0, 2), (4, -3 * drift, -62), 13, 23, 0, 6)
    for k in range(7):
        a = 2 * np.pi * k / 7 + .3
        limb((np.cos(a) * 7, np.sin(a) * 9, -20), (np.cos(a) * 16 + 6, np.sin(a) * 25 - 9 * drift, -98 - 7 * np.sin(a - drift)), 9, 9.5, 0, 7)
    for y, z in ((-14, -112), (-3, -107)):
        limb((5, y * drift, z + 14), (6, y * drift, z), 4.4, 3.6, 1)
        limb((6, y * drift, z), (0, y * drift, z - 13), 3.8, 2.4, 1)
    limb((-3, 0, 44), (-6, 1, 55), 5, 4.8, 1)
    limb((-9, 1, 61), (-7, 1, 69), 8.4, 10, 1, 3)
    for s, (ey, ez, hy, hz) in zip((-1, 1), arms):
        elbow, hand = np.array([-7, ey, ez]), np.array([-14, hy, hz])
        cuff = elbow + (hand - elbow) * .70
        limb((-2, s * 14, 41), elbow, 8, 8)
        limb(elbow, cuff, 8, 11)
        limb(cuff, cuff + (5, s * 1, -15), 10, 5, 0, 5)
        limb(elbow, hand, 4.4, 3.6, 1, 1.5)
        limb(hand, hand + (hand - elbow) * .26 + (0, 0, -2), 4.8, 3.4, 1, 2)
    limb((-1, -10.5, 4), (-1, 10.5, 4), 7.6, 7.6, 2, 1)
    # Hair in a few heavy locks. All of them drift to one side.
    limb((0, 0, 72), (2, 4 * drift, 78), 11, 9.5, 3, 3)
    for k, (rise, long) in enumerate(((.98, 38), (.70, 54), (.42, 54), (.16, 42))):
        t = np.linspace(0, 1, 7)
        y = drift * (5 + long * t * (1 - .35 * rise))
        z = 79 - 5 * k + long * t * rise + 7 * np.sin(t * 5.2 + k * .8) * t
        line = np.stack([2 + 6 * t + 3 * np.sin(k * 2.), y, z], 1)
        for i in range(6):
            limb(line[i], line[i + 1], 7.2 * (1 - t[i]) ** .8 + 2.2, 7.2 * (1 - t[i + 1]) ** .8 + 2.2, 3, 2.5)
    model.clay(c, paints, shade=lambda p, n, dye, *_: dye * light)
    t = np.linspace(0, 1, 14)
    # Their eyes are shut.
    shut = Stuff(robe[0], line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, glow=glow * .6, finish=Finish('Skin'))
    for s in (-1, 1):
        q = np.linspace(-1, 1, 5)
        tube(model, f(np.stack([-17.6 + 1.6 * np.abs(q + s * .3), 1 + s * 4.6 + q * 2.6, 66 - 1.3 * (1 - q * q)], 1)), .75 * size, shut, rng, sides=5)
    for s, long in ((-1, 92), (1, 74)):
        y = s * 7 - drift * long * t * .30 + 6 * np.sin(t * 5 + s) * t
        ribbon(model, f(np.stack([-14 - 5 * t, y, 3 - long * t], 1)), 5 * size, trim, glow=glow, light=light, tip=.45, finish=Fabric('Satin'))


def fish(model, rng, at, long, dye, *, glow=0., way=1, light=1.):
    """Flat and quick to read: a body and a tail."""
    body = [(-.5, 0), (-.28, .17), (.06, .19), (.30, .05), (.5, .19), (.42, 0), (.5, -.17), (.30, -.05), (.06, -.20), (-.28, -.15)]
    q = np.array(body) * (long * way, long)
    plate(model, q, Stuff(dye, glow=glow, vary=(4, .03, .04), line=.3, finish=Finish('Scales')), rng, frame=Frame(at, roll=rng.normal(0, 7), yaw=rng.normal(0, 14)), deep=long * .10, bevel=long * .035, band=1, split=0, back=True, light=light)


def leviathan(model, rng, spine, thick, *, dye=0x0b272c, belly=0x5fa898, eye=0xf0e2a0):
    """Something that has been turning here since before the doors were shut. Its skin hangs in long folds."""
    spine = np.asarray(spine, np.float64)
    m = 64
    v = np.linspace(0, 1, m)
    at = np.stack([np.interp(v, np.linspace(0, 1, len(spine)), spine[:, k]) for k in range(3)], 1)
    for _ in range(40):
        at[1:-1] = (at[:-2] + 2 * at[1:-1] + at[2:]) / 4
    way = np.gradient(at, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    # From the tail to the mouth.
    r = thick * np.interp(v, [0, .12, .30, .55, .76, .88, .95, 1], [.05, .16, .46, .92, 1., .86, .60, .10])
    up = np.cross(np.cross(way, (0, 0, 1.)), way)
    up /= np.linalg.norm(up, axis=1, keepdims=True)
    out = np.cross(way, up)
    a = np.linspace(0, 2 * np.pi, 41)
    grooves = 1 - .045 * np.clip(-np.sin(a), 0, 1) * (np.cos(a * 22) > .1)
    p = at[:, None] + (r[:, None] * grooves)[..., None] * (np.cos(a)[None, :, None] * out[:, None] + np.sin(a)[None, :, None] * up[:, None] * .86)
    blot = noise.fbm(p.reshape(-1, 3) * .02, 2, 5).reshape(p.shape[:2])
    n = (p - at[:, None]).reshape(-1, 3)
    m1 = (n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)).reshape(p.shape)
    # The throat is pale and grooved, the back carries spots.
    low = np.clip((-m1[..., 2] * .9 - m1[..., 0] * .42) * 2.4 - .35, 0, 1) * np.interp(v, [.35, .6], [0, 1])[:, None]
    tone = mix(np.broadcast_to(linear(dye), p.shape), np.broadcast_to(linear(belly), p.shape), low * (.35 + .65 * (np.cos(a * 22) > -.2)))
    spots = np.clip(noise.value(p.reshape(-1, 3) * .035, 8).reshape(p.shape[:2]) * 3 - 1.1, 0, 1) * np.clip(m1[..., 2] * 2, 0, 1)
    tone = mix(tone, np.broadcast_to(linear(belly), p.shape), np.clip(.55 * spots + .5 * np.clip(m1[..., 2] * 2.4 - 1.5, 0, 1), 0, 1)) * (1 + .25 * np.round(blot * 2)[..., None] / 2)
    i = np.arange(m * 41).reshape(m, 41)
    quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 4)
    skin = Stuff(dye, wear=0, finish=Finish('Scales'))
    emit(model, p.reshape(-1, 3), n, quads, skin, rng, dye=tone.reshape(-1, 3), glow=.12)
    dark = Stuff(dye, vary=(0, 0, 0), line=.4, glow=.08, finish=Finish('Scales'))
    fin = Stuff(0x3d7c76, vary=(0, 0, 0), line=.5, glow=.10, finish=Finish('Skin'))
    k = int(m * .74)
    f = at[k] - up[k] * r[k] * .62
    q = np.array([(0, .25), (.35, .30), (.80, .02), (1.0, -.42), (.72, -.36), (.52, -.30), (.30, -.32), (.05, -.16)]) * thick
    plate(model, q * (-1.7, 1.7), fin, rng, frame=Frame(f + (-r[k] * .75, 0, 0), roll=38, yaw=10), deep=10, bevel=4, band=5, split=0, back=True)
    plate(model, q * (-1.2, 1.2), dark, rng, frame=Frame(f + (r[k] * .6, 60, 0), roll=60, yaw=10), deep=10, bevel=4, band=3, split=0, back=True)
    f = at[2]
    q = np.array([(0, -.1), (.5, .1), (.9, .62), (.55, .55), (.12, .28), (-.2, .62), (-.62, .74), (-.42, .3), (-.3, 0)]) * thick * 1.05
    plate(model, q * (-1, 1), dark, rng, frame=Frame(f, roll=8, yaw=20), deep=8, bevel=4, band=3, split=0, back=True)

    def skin_at(share, turn):
        """A point of the side that we see, `turn` radians above its middle."""
        k = min(int(m * share), m - 1)
        side = out[k] if out[k][0] < 0 else -out[k]
        return at[k] + (side * np.cos(turn) + up[k] * np.sin(turn) * .86) * r[k] * 1.01, unit(side * np.cos(turn) + up[k] * np.sin(turn))
    # A long mouth, and above its corner a small eye under a heavy lid.
    lip = np.array([skin_at(q, h)[0] for q, h in zip(np.linspace(.985, .80, 12), (.10, .06, .02, -.03, -.08, -.12, -.15, -.16, -.15, -.10, -.02, .10))])
    tube(model, lip, thick * .028, Stuff(0x061b1f, line=0, top=0, vary=(0, 0, 0), finish=Finish('Skin')), rng, sides=6)
    spot, way = skin_at(.835, .42)
    spun(model, spot, way, [(thick * .135, -8, 0), (thick * .125, 1, .6), (thick * .085, 4, 1), (thick * .075, 1, 0)], fin, rng, sides=16)
    spun(model, spot, way, [(thick * .078, 0, 0), (thick * .06, 3, 0), (thick * .03, 4.6, 0), (0, 5, 0)], Stuff(eye, glow=1.1, rough=.2, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0), rng, sides=14)
    f = Frame(spot + way * 5.4)
    plate(model, np.array([(0, .5), (.17, 0), (0, -.5), (-.17, 0)]) * thick * .12, BLACK, rng, frame=f, deep=1, bevel=.3, band=.2, split=0)
    plate(model, np.array([(-.62, .1), (-.4, .52), (0, .66), (.4, .52), (.62, .1), (.2, .20), (-.2, .20)]) * thick * .15, dark, rng, frame=f.then((-1.5, 0, 0), roll=-8), deep=6, bevel=1, band=.6, split=0)


def still_water(model, rng, y, low, high, z1):
    """The face of the water that does not run out: a rounded foot, a bright line where it touches the stone, and bubbles that have stopped."""
    v, u = np.meshgrid(np.linspace(0, 1, 9), np.linspace(-1, 1, 40), indexing='ij')
    a = v * np.pi / 2
    x = 560 - np.cos(a) * (32 + 4 * np.sin(u * 4 + 1))
    z = np.sin(a) * (17 + 3 * np.sin(u * 3.1)) - 1
    t = np.clip(v ** 3 + .10 * noise.value(np.stack([u.ravel() * 5, v.ravel() * 2, 0 * u.ravel()], 1), 4).reshape(u.shape), 0, 1)
    dye = mix(np.broadcast_to(linear(0x0c3f42), (*v.shape, 3)), np.broadcast_to(linear(0x9beadb), (*v.shape, 3)), t)
    props.sheet(model, np.stack([x, y + u * (low - 1), z], -1), dye=dye, glow=.55, wear=0, finish=Finish('Water', wear=1.))
    line = Stuff(0x8fe6d8, glow=.9, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, finish=Finish('Water'))
    h = np.linspace(.03, 1, 26)
    for s in (-1, 1):
        half = low + (high - low) * h
        tube(model, np.stack([np.full(26, 563.), y + s * (half - 1.5 - 1.6 * np.sin(h * 21 + s)), h * z1], 1), .8 + .7 * np.abs(np.sin(h * 9 + s)), line, rng, sides=4)
    ball = Stuff(0x9fe6da, glow=.6, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, finish=Finish('Water', wear=.7))
    # They rise in two strings from the lips of those who hang here.
    for y0, z0, x in ((y + 84, 330, 860), (y - 60, 344, 860), (y - 128, 96, 600), (y + 138, 150, 610)):
        for k in range(4):
            r = (6, 4.2, 3, 2.2)[int(rng.integers(4))]
            at = (x + rng.uniform(-8, 8), y0 + rng.uniform(-9, 9), z0 + k * rng.uniform(13, 24))
            spun(model, at, (0, 0, 1), [(0, -r, 0), (r * .7, -r * .7, 0), (r, 0, 0), (r * .7, r * .7, 0), (0, r, 0)], ball, rng, sides=10)


def still_room(rng):
    """On the left a basin as wide as a sea. On the right one more who was never reached."""
    made = Model('DeepFar15')
    y, z = np.meshgrid(np.linspace(-2300, 60, 80), np.linspace(-420, 760, 50))
    m, h = sight(-355, 330, 2300)
    t = np.exp(-((y - m) / 420) ** 2 - ((z - h) / 260) ** 2)
    # Light comes down in broad shafts.
    q = y + (z - 700) * .34
    shafts = np.clip(noise.value(np.stack([q.ravel() * .006, 0 * q.ravel(), 0 * q.ravel()], 1), 3).reshape(y.shape), 0, 1)
    t = np.clip(.04 + .74 * t + .30 * shafts * np.clip((z + 200) / 800, 0, 1), 0, 1)
    dye = mix(np.broadcast_to(linear(0x0c3a3e), (*y.shape, 3)), np.broadcast_to(linear(0xa6ecdc), (*y.shape, 3)), t)
    props.sheet(made, np.stack([np.full_like(y, 2300.), y, z], -1), dye=dye, glow=1.15, wear=0, rough=1)
    p = lambda y, z, x: (x, *sight(y, z, x))
    leviathan(made, rng, [p(-735, 350, 1750), p(-630, 295, 1640), p(-540, 245, 1540), p(-440, 225, 1480), p(-325, 245, 1420), p(-214, 215, 1370), p(-120, 165, 1340)], 112)
    for y0, x, r, high in ((-548, 1950, 40, 560), (-405, 2050, 38, 700), (-262, 1900, 36, 470)):
        y0, z0 = sight(y0, -30, x)
        pillar(made, rng, (x, y0, z0), r, high, Stuff(0x2a5d5e, vary=(3, .02, .03), finish=Finish('Stone')))
    shades = (0x1c4a4c, 0x23585a, 0x17393d)
    for _ in range(17):
        x = rng.uniform(900, 1250)
        fish(made, rng, p(rng.uniform(-560, -160), rng.choice([rng.uniform(80, 130), rng.uniform(300, 420)]), x), rng.uniform(22, 40), int(rng.choice(shades)), glow=.2, way=-1)
    # The bottom of the basin, with what stood there.
    for k in range(15):
        x = rng.uniform(1100, 2100)
        y0, z0 = sight(rng.uniform(-620, -110), -40, x)
        mason.rock(made, (x, y0, z0), (rng.uniform(60, 150), rng.uniform(80, 170), rng.uniform(50, 120)), Stuff(0x1d4144, vary=(3, .02, .03), finish=Finish('Rock')), rng, grain=0)
    # The chamber on the right.
    y, z = np.meshgrid(np.linspace(80, 860, 60), np.linspace(-330, 640, 50))
    m, h = sight(400, 330, 1300)
    r = np.hypot((y - m) / 215, (z - h) / 250)
    q = y + (z - 700) * .22
    shafts = np.clip(noise.value(np.stack([q.ravel() * .013, 0 * q.ravel(), 0 * q.ravel()], 1), 9).reshape(y.shape), 0, 1)
    t = np.clip(np.exp(-r ** 2) * .86 + .26 * shafts * np.clip((z + 200) / 700, 0, 1), 0, 1)
    dye = mix(np.broadcast_to(linear(0x0e4246), (*y.shape, 3)), np.broadcast_to(linear(0xb4f2e2), (*y.shape, 3)), t)
    props.sheet(made, np.stack([1300 - 260 * np.clip(np.abs(y - 470) / 390, 0, 1) ** 2, y, z], -1), dye=dye, glow=1.2, wear=0, rough=1)
    drowned(made, rng, p(470, 322, 1150), .80, robe=(0x2f7f7c, 0x59a89f, 0x8ccabd), skin=(0x4f9a92, 0x7cbcb0, 0xa5d8ca), hair=0x2f7f7c, trim=0x59a89f, yaw=160, lean=5, glow=.55, fine=3.4, arms=((-32, 40, -50, 24), (34, 46, 58, 62)))
    for s in (-1, 1):
        for x in (760, 960):
            y0, z0 = sight(387 + s * (196 if x < 800 else 170), 0, x)
            pillar(made, rng, (x, y0, z0 - 30), 38, 640, Stuff(0x1f5254, vary=(3, .02, .03), glow=.10, finish=Finish('Stone')))
    # Beyond the outer doors there is only depth.
    for y0, y1 in ((-2300, -1000), (900, 2300)):
        y, z = np.meshgrid(np.linspace(y0, y1, 24), np.linspace(-300, 760, 20))
        t = np.clip(.18 + .5 * np.exp(-((y - np.sign(y0) * 1500) / 330) ** 2 - ((z - 220) / 300) ** 2), 0, 1)
        props.sheet(made, np.stack([np.full_like(y, 2200.), y, z], -1), dye=mix(np.broadcast_to(linear(0x0f3f43), (*y.shape, 3)), np.broadcast_to(linear(0xa8efe0), (*y.shape, 3)), t), glow=1.1, wear=0, rough=1)
    return made


def layer15(rng):
    low, high, top = 126, 206, 404
    door = funnel(387, low, high, -5, top)
    teeth = [fang(y, 62, 54, 424) for y in (-500, -355, -210)]
    side = [fang(-1000, 84, 30, 400), fang(1080, 84, 30, 400)]
    hall = base(15, rng, [door, *teeth, *side])
    z = np.linspace(-2, top, 24)
    for s in (-1, 1):
        w = low + (high - low) * np.clip((z + 5) / (top + 5), 0, 1)
        surround(hall, rng, np.column_stack([387 + s * w, z]), 50, side=s, long=66)
        # Bands of bronze hold the stones against the weight behind them.
        for h in (96, 300):
            b = low + (high - low) * h / top
            cut(hall, Frame((516, 387 + s * (b + 26), h), roll=-s * 11), (0, 0, 0), (12, 36, 15), VERDIGRIS, rng, bevel=4, inset=4, grain=20)
            stud(hall, (502, 387 + s * (b + 40), h), 7, BRONZE, rng)
            stud(hall, (502, 387 + s * (b + 12), h), 7, BRONZE, rng)
    lintel(hall, rng, 387, high + 50, top, high=66, count=7, spread=.10)
    for o in teeth + side:
        half = 62 if o in teeth else 84
        z0, z1 = (54, 424) if o in teeth else (30, 400)
        q = np.linspace(.0, 1, 20)
        for s in (-1, 1):
            surround(hall, rng, np.column_stack([o.y + s * half * q ** .72, z0 + (z1 - z0) * q]), 15 if o in teeth else 34, side=s, long=70, x=522 if o in teeth else 534, deep=56, bevel=4, inset=3)
    lintel(hall, rng, -355, 226, 424, high=52, count=6, spread=.05)
    for o in side:
        lintel(hall, rng, o.y, 112, 400, high=56, count=3)
    crown(hall, rng, 540)
    for y in (-815, -635, 700, 905):
        column(hall, rng, (482, y, 0))
    still_water(hall, rng, 387, low, high, top)
    # Two of the three hang close enough to throw their shadows into the hall.
    drowned(hall, rng, (650, *sight(428, 196, 650)), 1.32, robe=(0x0b262c, 0x184549, 0x2f6d6b), skin=(0x33635f, 0x6fa89c, 0xa9d3c4), hair=0x0e2c31, yaw=8, lean=-9, fine=3.0, light=.8)
    drowned(hall, rng, (820, *sight(296, 292, 820)), 1.02, robe=(0x17494d, 0x2d7170, 0x529b92), skin=(0x3f8682, 0x74b3a8, 0xa3d6c8), hair=0x1c565a, trim=0x5a6a58, yaw=-14, lean=8, glow=.2, fine=3.2, drift=-1., arms=((-30, 62, -38, 96), (35, 40, 60, 28)))
    for y, z, x, w in ((250, 330, 640, -1), (270, 306, 690, -1), (228, 292, 670, -1), (468, 120, 640, 1), (440, 98, 700, 1)):
        fish(hall, rng, (x, *sight(y, z, x)), 30, 0x1f5a5c, way=w, glow=.1)
    sign(hall, rng, (520, 802, 350), 40)
    for y, r in ((-590, 44), (-120, 50), (640, 58)):
        coral(hall, rng, (464, y, 0), r, arms=4)
    weeds(hall, rng, ((500, -700, 4, 150), (505, -290, 3, 70), (500, 770, 4, 160)))
    fringe(hall, rng)
    return hall, still_room(rng)


# ── Layer 16: the court that hangs from the roof ───────────────────────────

def bowl_frame(model, rng, y, half, z0, z1, *, band=46., stuff=TRIM, x=534., **how):
    """The stones of an arch that was turned over. Its keystone points at the floor."""
    a = np.linspace(np.pi, 2 * np.pi, 40)
    q = .42 * band / half
    for part in (a[a < 1.5 * np.pi - q], a[a > 1.5 * np.pi + q]):
        arc = np.column_stack([y + np.cos(part) * half, z0 + half + np.sin(part) * half])
        line = np.concatenate([[[y - half, z1]], arc]) if part[0] < 1.2 * np.pi else np.concatenate([arc, [[y + half, z1]]])
        surround(model, rng, line, band, x=x, stuff=stuff, long=54, **how)
    w = half * np.sin(q) - 2
    corners = [(px, y + s * b, zz) for px in (x - 10, x + 60) for s in (-1, 1) for zz, b in ((z0 + 5, w), (z0 - band * 1.25, w * 1.5))]
    mason.hew(model, corners, stuff, rng, chips=0, wonky=(0, .01, .01), **how)


def throne(model, rng, f, *, fine=2.7, light=1.):
    """The King's own seat, of bone and coral. In its frame it stands on its feet. The hall decides which way is down."""
    paints = {
        0: BONE,
        1: Paint(0x45120f, 0xa03a26, 0xcf6a44, jitter=.05, edge=.5, finish=Finish('Bone'), polished=.8),
        2: Paint(0x6a4a1c, 0xd8a648, 0xffe09a, jitter=.02, edge=.6, finish=Finish('Gold')),
        3: Paint(0x3a1416, 0x8c3230, 0xc8604a, jitter=.03, edge=.4, finish=Fabric('CutVelvet', axis='y')),
        4: Paint(0x12262a, 0x274a4c, 0x4a7a76, jitter=.03, edge=.5, finish=Finish('Bone')),
    }
    corners = np.array([f((x, y, z)) for x in (-92, 62) for y in (-140, 140) for z in (-10, 372)])
    c = Clay(corners.min(0), corners.max(0), fine)
    size = f.size

    def limb(a, b, ra, rb=None, part=0, melt=3.):
        a, b, rb = f(a), f(b), ra if rb is None else rb
        r = max(ra, rb) * size
        c.add(lambda p: capsule(p, a, b, ra * size, rb * size), np.minimum(a, b) - r, np.maximum(a, b) + r, part * 1000, melt)

    def chain_of(line, r0, r1, part=0, melt=3.):
        r = np.linspace(r0, r1, len(line))
        for i in range(len(line) - 1):
            limb(line[i], line[i + 1], r[i], r[i + 1], part, melt)

    def slab(middle, half, part, radius=5., melt=1.):
        m = f(middle)
        turned = f.turned
        h = np.asarray(half) * size

        def shape(p):
            return box_far((p - m) @ turned, h, radius)
        reach = np.abs(turned) @ h + radius
        c.add(shape, m - reach, m + reach, part * 1000, melt)

    def box_far(q, h, radius):
        d = np.abs(q) - h + radius
        return np.linalg.norm(np.maximum(d, 0), axis=-1) + np.minimum(d.max(-1), 0) - radius
    # Four thigh bones carry the seat.
    for x, sx in ((-40, -1), (34, 1)):
        for s in (-1, 1):
            top, foot = np.array([x, s * 52, 58]), np.array([x + sx * 6, s * 62, 10])
            limb(top, foot, 10, 9)
            for p in (top, foot):
                limb(p + (0, -6, 0), p + (0, 6, 0), 13, 13, 0, 4)
    # A heavy seat with a cushion that has kept its color.
    slab((-2, 0, 76), (56, 74, 15), 4, 5)
    slab((-58, 0, 76), (4, 66, 8), 2, 2)
    for s in (-1, 1):
        for k in range(3):
            limb((-60, s * (22 + 20 * k), 76), (-61, s * (22 + 20 * k), 76), 5.5, None, 0, 1)
    slab((-10, 0, 98), (46, 58, 13), 3, 11, 1)
    # Tusks for arms, thick behind, with their points turned up in front.
    for s in (-1, 1):
        t = np.linspace(0, 1, 10)
        line = np.stack([34 - 112 * t, s * (78 + 12 * np.sin(np.pi * t)), 158 - 22 * np.sin(np.pi * t * .85) + 34 * t ** 3], 1)
        chain_of(line, 14, 5)
        limb((-36, s * 74, 88), (-42, s * 86, 136), 9.5, 8)
        limb((-36, s * 74, 90), (-36, s * 74, 91), 13, None, 0, 4)
        limb((-10, s * 88, 141), (-14, s * 89, 141), 17.5, None, 2, .5)
    # The back is one great shell, and two spines hold it.
    fan = np.linspace(-1, 1, 11)
    for u in fan:
        top = 286 + 40 * np.cos(u * 1.35)
        limb((34, u * 22, 92), (22, u * 62, top - 26), 8, 10.5, 4, 3)
        limb((22, u * 62, top - 26), (21, u * 63, top - 20), 11, None, 4, 3)
    for s in (-1, 1):
        for k in range(13):
            z = 96 + k * 16.5
            y = s * (56 + 1.75 * k)
            limb((24, y - 5, z), (24, y + 5, z), 12.5 - .28 * k, None, 0, 2)
            limb((14, y, z), (5, y + s * 3, z + 5), 5.5, 2.5, 0, 2)
        limb((22, s * 78, 312), (22, s * 78, 313), 16, None, 0, 5)
        limb((22, s * 78, 322), (20, s * 84, 344), 8, 2.6, 0, 3)
    # A ring of gold, where the head of the King was, and the arrow that he gave to everybody.
    m = np.array([6., 0, 232])
    a = np.linspace(0, 2 * np.pi, 25)
    for p, q in zip(a, a[1:]):
        limb(m + (0, np.cos(p) * 40, np.sin(p) * 40), m + (0, np.cos(q) * 40, np.sin(q) * 40), 7, None, 2, .5)
    limb(m + (2, 0, -20), m + (2, 0, 12), 5.5, None, 2, .5)
    for s in (-1, 1):
        limb(m + (2, 0, 24), m + (2, s * 18, 4), 5.5, 4.5, 2, 1)
    # Coral has grown out of the crown and out of the feet.
    def grow(p, way, r, long, depth):
        q = p + way * long
        if abs(q[1]) > 130 or q[2] > 364 or q[2] < 0:
            return
        limb(p, q, r, r * .84, 1, r * .8)
        if depth == 0:
            limb(q, q + (0, 0, .1), r * 1.12, None, 1, r * .5)
            return
        for s in (-1, 1) if rng.random() < .85 else (rng.choice([-1, 1]),):
            grow(q, unit(way + (rng.normal(0, .15), s * rng.uniform(.35, .7), rng.uniform(.05, .45))), r * .80, long * rng.uniform(.70, .92), depth - 1)
    for k in range(6):
        u = -1 + k / 2.5
        grow(np.array([20., u * 47, 292 + 20 * np.cos(u * 1.3)]), unit((.0, u * .55, 1.)), 6.4, 20 - 3 * abs(u), 2)
    for s in (-1, 1):
        grow(np.array([36., s * 84, 120]), unit((0, s * .8, .8)), 7.5, 20, 1)
    model.clay(c, paints, shade=lambda p, n, dye, *_: dye * light)


def drop(model, rng, at, r, *, glow=.8, color=0xbdfff2):
    """Water that has left the pool. Its tail points at where it came from."""
    ball = Stuff(color, glow=glow, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, finish=Finish('Water', wear=.9))
    spun(model, at, (0, 0, 1), [(0, -r * 3.2, 0), (r * .28, -r * 1.9, 0), (r * .75, -r * .7, 0), (r, .1 * r, 0), (r * .72, r * .75, 0), (0, r, 0)], ball, rng, sides=9)


def hanging_nave(rng):
    """Behind it the whole court stands on the roof and looks at us with its head down."""
    made = Model('DeepFar16')
    dark = Stuff(0x25403f, 0x2e4039, vary=(3, .02, .03), finish=Finish('Stone'))
    mid = Stuff(0x3a5b59, vary=(3, .02, .02), finish=Finish('Stone'))
    pale = Stuff(0x5f8a84, vary=(3, .02, .02), finish=Finish('Stone'))
    level, end = -170., 2380.
    for y0 in (387, -372):
        middle, z0 = sight(y0, 300, end)
        lo, hi = (60, middle + 1500) if y0 > 0 else (middle - 1500, 40)
        door = [bowl(middle, 150, z0 - 190, z0 + 260)]
        masonry(made, rng, pale, end, level - 40, 470, door, y0=lo, y1=hi, tall=(70, 100), grain=0, inset=8)
        bowl_frame(made, rng, middle, 150, z0 - 190, z0 + 260, band=48, stuff=pale, x=end - 12, grain=0)
        # The light behind the last arch.
        y, z = np.meshgrid(np.linspace(middle - 290, middle + 290, 30), np.linspace(level, 520, 24))
        t = np.clip(1.05 - np.hypot((y - middle) / 260, (z - z0) / 330), 0, 1)
        props.sheet(made, np.stack([np.full_like(y, end + 180), y, z], -1), dye=mix(np.broadcast_to(linear(0x2f8f86), (*y.shape, 3)), np.broadcast_to(linear(0xd8fff0), (*y.shape, 3)), t), glow=1.9, wear=0, rough=1)
        sea(made, 640, end, max(lo, 40) if y0 > 0 else lo, min(hi, -30) if y0 < 0 else hi, level, near=0x0d3437, away=0x4a9b92, glow=.07, waves=.8, seed=int(abs(y0)))
        for x, off, size in ((900, 128, 1.22), (1210, 122, 1.14), (1580, 116, 1.05), (1990, 106, .95)):
            m, top = sight(y0, 452, x)
            tone = dark if x < 1300 else mid
            armour = tone.finished(Finish('Bronze'))
            trim = Stuff(0x6f7f5c, vary=(3, .02, .03), finish=Finish('Bronze')) if x < 1300 else armour
            for s in (-1, 1):
                sentry(made, rng, (x, m + s * off, top + 60 * size), yaw=s * 16, size=size, roll=180, shells=0, metal=armour, trim=trim, cloth=tone)
                pillar(made, rng, (x + 150, m + s * (off + 96), level - 20), 34, 700, mid if x < 1500 else pale, sides=16)
    for y0, lo, hi in ((-1010, -2300, -1500), (1085, 1380, 2300)):
        depth(made, 2250, lo, hi, middle=sight(y0, 280, 2250), wide=300, tall=260, glow=.55, light=0x86d2c6)
    return made


def layer16(rng):
    big, small = (387, 178, 58, 470), (-372, 122, 92, 452)
    side = [(-1010, 104, 120, 440), (1085, 104, 120, 440)]
    holes = [bowl(*q) for q in (big, small, *side)]
    hall = base(16, rng, holes)
    for q in (big, small, *side):
        bowl_frame(hall, rng, *q, band=50 if q is big else 42)
    # The wall is upside down as well: its cornice runs along the floor and its wedges point at the roof.
    skip = lambda y, w: any(abs(y - o[0]) < w for o in ((387, 128), (-372, 92), (-1010, 60), (1085, 60)))
    for k in range(27):
        y = -1140 + 88 * k
        if skip(y, 0) or skip(y - 30, 0) or skip(y + 30, 0):
            continue
        cut(hall, Frame((516, y, 62), roll=180), (17, 0, 29), (17, 12, 29), TRIM, rng, top=(1, 3.3), hide=((1, 0, 0),), bevel=5.5, inset=4, wonky=(0, .03, .02))
    y = -1180.
    while y < 1180:
        w = rng.uniform(110, 170)
        mason.block(hall, (534, y + w / 2, 497), (26, w / 2 - 2, 20), TRIM, rng, wonky=(0, .01, .04))
        mason.block(hall, (520, y + w / 2, 600), (30, w / 2 - 2, 76), STONE, rng, wonky=(0, .01, .04), light=.7)
        y += w
    # Steps go down from the roof to the seat.
    for z, half, deep in ((600, 178, 118), (560, 146, 98), (526, 116, 78)):
        for s in (-1, 0, 1):
            mason.block(hall, (490 - deep * .30, 387 + s * half * .667, z), (deep * .72, half / 3 - 2, 18 if z < 590 else 40), TRIM if z != 560 else STONE, rng, hide=((1, 0, 0),), bevel=6)
    throne(hall, rng, Frame((456, 387, 520), roll=180, size=1.10))
    pool(hall, rng, (472, 387), 48, 130, dye=0x12494b, middle=0x9ff2e2, rim=0x3c8f88, seed=4, glow=.9, wobble=.12)
    for k, h in enumerate((26, 52, 80, 106, 130)):
        for y, q in ((387, 0), (300, 18), (474, 30)):
            drop(hall, rng, (440 + rng.uniform(-12, 12), y + rng.uniform(-7, 7), h * (1 if q == 0 else 2.1) + q), rng.uniform(3.2, 5.6) * (1 - .09 * k))
    # One of the guard hangs where everybody can see that his sword is a real one.
    mason.block(hall, (470, -212, 606), (52, 58, 34), TRIM, rng)
    sentry(hall, rng, (462, -212, 572), yaw=-14, size=1.52, roll=180, eyes=.8, shells=0)
    column(hall, rng, (482, -560, 0), broken=.42)
    for y in (-800, -90, 660, 880):
        column(hall, rng, (482, y, 0))
    # What broke off lies where it fell.
    for x, y, yaw, r in ((420, -452, 70, 38), (366, -550, 25, 36)):
        f = Frame((x, y, r - 4), yaw=yaw)
        spun(hall, f((0, 0, 0)), f.way((1, 0, 0)), [(0, -44, 0), (r * .86, -44, .3), (r, -40, 1), (r, 38, .8), (r * .9, 43, .4), (0, 43, 0)], WET, rng, sides=30, flutes=10, deep=4, twist=.5)
    for y, r in ((-690, 48), (600, 56), (-470, 30)):
        coral(hall, rng, (452, y, 0), r, arms=4)
    weeds(hall, rng, ((500, -650, 3, 120), (505, 742, 4, 160)))
    fringe(hall, rng)
    return hall, hanging_nave(rng)


# ── Layer 17: the ward ─────────────────────────────────────────────────────

def ward(model, rng, y, z, r):
    """A round shield of bronze over the hole in the wall. Claws press it shut, chains pull it shut, and one small lock of gold keeps it shut."""
    x = 500.
    heavy = Stuff(0x3f5f58, 0x5f5a3c, vary=(5, .04, .04), line=.6, often=.2, finish=Finish('Bronze'), polished=.50)
    dark = Stuff(0x2a4544, 0x3a3f30, vary=(4, .03, .03), line=.5, finish=Finish('Bronze'), polished=.55)
    # Four leaves meet in a cross, and light stands in the joints between them.
    for q in range(4):
        a = np.linspace(q * np.pi / 2 + .035, (q + 1) * np.pi / 2 - .035, 13)
        for r0, r1, front, stuff in ((r * .70, r - 5, x + 24, dark), (r * .42, r * .70 - 6, x + 6, heavy)):
            outer, inner = np.column_stack([np.cos(a), np.sin(a)]) * r1, np.column_stack([np.cos(a), np.sin(a)])[::-1] * r0
            plate(model, np.concatenate([outer, inner]), stuff, rng, frame=Frame((front, y, z)), deep=30, bevel=5, band=6, split=1)
        for k in range(4):
            b = q * np.pi / 2 + np.pi / 2 * (k + .5) / 4
            stud(model, (x + 21, y + np.cos(b) * r * .855, z + np.sin(b) * r * .855), 8, BRONZE, rng, np.degrees(b))
        # A sign on every leaf: the arrow, and all of them look inward.
        b = q * np.pi / 2 + np.pi / 4
        f = Frame((x + 1, y + np.cos(b) * r * .555, z + np.sin(b) * r * .555), roll=np.degrees(b) + 90 if True else 0)
        glyph(model, rng, 0, Frame(f.at, roll=np.degrees(b) - 90), 36, BRONZE, 6)
    # The hub, with a collar.
    spun(model, (x, y, z), (-1, 0, 0), [(r * .43, -26, 0), (r * .43, 0, .3), (r * .41, 5, 1), (r * .35, 8, .3), (r * .335, 4, 0), (r * .24, 4, 0), (r * .22, 14, 1), (r * .20, 16, .3), (0, 16, 0)], heavy, rng, sides=36)
    for k in range(12):
        b = 2 * np.pi * k / 12
        stud(model, (x - 9, y + np.cos(b) * r * .382, z + np.sin(b) * r * .382), 4.5, BRONZE, rng, np.degrees(b))
    # The lock. It is the only gold in the hall.
    f = Frame((x - 34, y, z - 4))
    spun(model, f((0, 0, 0)), (-1, 0, 0), [(25, -18, 0), (25, 0, .4), (22, 5, 1), (18, 6, .3), (0, 7, 0)], GOLD, rng, sides=8, turned=np.pi / 8)
    a = np.linspace(-.1, np.pi + .1, 15)
    tube(model, f(np.stack([0 * a + 6, np.cos(a) * 15, 21 + np.sin(a) * 21], 1)), 4.6, GOLD, rng, sides=8)
    spun(model, f((-6, 0, 3)), (-1, 0, 0), [(5.4, 0, 0), (5.4, 1.4, 0), (0, 1.5, 0)], BLACK, rng, sides=12)
    plate(model, [(-2.4, 2), (2.4, 2), (4, -11), (-4, -11)], BLACK, rng, frame=f.then((-7.4, 0, 0)), deep=1, bevel=.3, band=.2, split=0)
    # Claws from the wall, each with three joints.
    for deg in (18, 90, 162, 234, 306):
        g = Frame((x + 4, y, z), roll=deg)
        cut(model, g, (10, r + 44, 0), (24, 30, 34), VERDIGRIS, rng, bevel=6, inset=5)
        cut(model, g, (-12, r + 14, 0), (17, 30, 23), heavy, rng, bevel=6, inset=5)
        tube(model, g([(-16, r + 26, 0), (-30, r - 2, 0), (-30, r - 30, 0), (-14, r - 58, 0), (2, r - 68, 0)]), np.array([20, 19, 15, 10, 3.]), VERDIGRIS, rng, sides=8, turned=np.pi / 8, squash=.8)
        spun(model, g((-20, r + 16, -26)), g.way((0, 0, 1)), [(0, 0, 0), (11, 0, .5), (11, 52, .5), (0, 52, 0)], BRONZE, rng, sides=12)


def drag(model, rng, a, b, *, link=40., slack=14., ring=True):
    """A chain as thick as an arm, under load."""
    chain(model, rng, a, b, link=link, thick=6.4, slack=slack, stuff=Stuff(0x6a4634, 0x4b3a34, vary=(6, .05, .05), line=.5, often=.25, finish=Finish('Iron'), polished=.72))


def cell(rng):
    """What is in there cannot be seen. What can be seen is that every wall looks at it."""
    made = Model('DeepFar17')
    dark = Stuff(0x2a4342, 0x343f36, vary=(3, .02, .03), finish=Finish('Stone'))
    mid = Stuff(0x3f605d, vary=(3, .02, .02), finish=Finish('Stone'))
    pale = Stuff(0x66908a, vary=(3, .02, .02), finish=Finish('Stone'))
    # Behind the ward: light, very near.
    y, z = np.meshgrid(np.linspace(130, 670, 30), np.linspace(-20, 560, 30))
    t = np.clip(1.15 - np.hypot((y - 400) / 250, (z - 250) / 250), 0, 1)
    props.sheet(made, np.stack([np.full_like(y, 700.), y, z], -1), dye=mix(np.broadcast_to(linear(0x2fa79a), (*y.shape, 3)), np.broadcast_to(linear(0xe2fff4), (*y.shape, 3)), t), glow=1.9, wear=0, rough=1)
    # On the left a passage goes down to the next ward. It faces the same way, and so do those who guard it.
    y0, x = -350, 1640
    m, high = sight(y0, 285, x)
    r, low = 196, high - 262
    masonry(made, rng, mid, x, low - 40, high + 420, [eye(m, high, r)], y0=m - 900, y1=m + 700, tall=(74, 106), grain=0, inset=8)
    wheel(made, rng, pale, (x - 18, m, high), r - 4, r + 50, 56, 16, chips=0, grain=0, inset=7)
    for q in range(4):
        a = np.linspace(q * np.pi / 2 + .05, (q + 1) * np.pi / 2 - .05, 11)
        for r0, r1, front in ((r * .70, r - 5, x + 12), (r * .40, r * .70 - 8, x - 2)):
            c, i = np.column_stack([np.cos(a), np.sin(a)]) * r1, np.column_stack([np.cos(a), np.sin(a)])[::-1] * r0
            plate(made, np.concatenate([c, i]), Stuff(0x2f4f4c, vary=(3, .02, .03), finish=Finish('Bronze')), rng, frame=Frame((front, m, high)), deep=20, bevel=6, band=6, split=0)
    spun(made, (x - 8, m, high), (-1, 0, 0), [(r * .41, -20, 0), (r * .41, 0, .3), (r * .38, 6, 1), (r * .30, 8, .3), (r * .22, 8, 0), (r * .2, 18, 1), (0, 20, 0)], Stuff(0x365a55, finish=Finish('Bronze')), rng, sides=26)
    armour = dark.finished(Finish('Bronze'))
    for deg in (18, 90, 162, 234, 306):
        g = Frame((x - 10, m, high), roll=deg)
        cut(made, g, (0, r + 24, 0), (26, 44, 26), armour, rng, bevel=7, inset=0, grain=0)
        tube(made, g([(-24, r + 24, 0), (-36, r - 6, 0), (-30, r - 38, 0), (-8, r - 66, 0)]), np.array([20, 18, 13, 4.]), armour, rng, sides=7)
    y, z = np.meshgrid(np.linspace(m - 260, m + 260, 22), np.linspace(high - 260, high + 260, 22))
    t = np.clip(1.15 - np.hypot(y - m, z - high) / 280, 0, 1)
    props.sheet(made, np.stack([np.full_like(y, x + 90), y, z], -1), dye=mix(np.broadcast_to(linear(0x3fb8aa), (*y.shape, 3)), np.broadcast_to(linear(0xe8fff6), (*y.shape, 3)), t), glow=2.2, wear=0, rough=1)
    sea(made, 640, x, m - 900, -20, low, near=0x10383b, away=0x3c8c84, glow=.05, waves=.9)
    for k in range(9):
        mason.block(made, (690 + k * 46, -330, -14 + (low + 14) * (k + 1) / 9), (26, 300, 12), dark, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)))
    for q, s in ((-458, -1), (-243, 1)):
        for d, size in ((1010, 1.5), (1330, 1.45)):
            yy, zz = sight(q, 0, d)
            trim = Stuff(0x57654a, finish=Finish('Bronze')) if d < 1200 else mid.finished(Finish('Bronze'))
            sentry(made, rng, (d, yy + s * (d - 1010) * .06, max(low, zz - 60)), yaw=180 - s * 14, size=size, shells=0, metal=armour, trim=trim, cloth=dark)
            pillar(made, rng, (d + 160, yy + s * (90 + (d - 1010) * .1), low - 10), 40, 760, mid)
    for q, lo, hi in ((-1010, -2300, -1500), (1085, 1380, 2300)):
        depth(made, 2250, lo, hi, middle=sight(q, 280, 2250), wide=300, tall=260, glow=.55, light=0x86d2c6)
    return made


def layer17(rng):
    y, z, r = 387, 262, 196
    seal = eye(y, z, r)
    view = eye(-350, 262, 150)
    side = [gate(-1010, 110, 250), gate(1085, 110, 250)]
    hall = base(17, rng, [seal, view, *side])
    wheel(hall, rng, TRIM, (524, y, z), r - 2, r + 54, 70, 17, start=.09, uneven=.10, chips=0, bevel=6)
    wheel(hall, rng, TRIM, (528, -350, 262), 148, 196, 66, 14, start=.1, uneven=.10, chips=0, bevel=6)
    for o in side:
        portal(hall, rng, o.y, 110, 250)
    ward(hall, rng, y, z, r)
    # Bars grow out of the wall around the second ring, and they are bent. Towards us.
    crown(hall, rng, 540)
    for q in (-830, -600, -90, 690, 905):
        column(hall, rng, (482, q, 0))
    # Two chains run from the ward to the floor and pull it shut.
    for a, b in (((468, y - 118, z + 96), (394, 190, 14)), ((468, y + 128, z + 84), (300, 610, 14)), ((470, y + 130, z - 70), (330, 566, 12))):
        drag(hall, rng, a, b)
    for x, q, turned in ((394, 186, 20), (298, 616, -24), (332, 572, -10)):
        f = Frame((x, q, 0), yaw=turned)
        cut(hall, f, (6, 0, 8), (34, 30, 9), RUST, rng, bevel=5, inset=5)
        a = np.linspace(0, np.pi, 11)
        tube(hall, f(np.stack([0 * a, np.cos(a) * 15, 14 + np.sin(a) * 20], 1)), 6, RUST, rng, sides=8)
        for s in (-1, 1):
            stud(hall, f((-18, s * 20, 17)), 5, BRONZE, rng)
    # He turns his back to us. Whatever he guards us from, it is not on our side.
    sentry(hall, rng, (438, -178, 0), yaw=146, size=1.66)
    # A second guard gave way.
    for q, c in ((-560, 44), (636, 50)):
        coral(hall, rng, (452, q, 0), c, arms=4)
    weeds(hall, rng, ((500, -700, 4, 150), (505, 790, 4, 160)))
    fringe(hall, rng)
    return hall, cell(rng)


# ── Layer 18: the Hollow Throne ────────────────────────────────────────────

SUN = 0xffd98a


def seat_line(y, z0=0., size=1.):
    """The outline of the King's seat, from the foot on the right, over the crest, to the foot on the left."""
    right = [(126, 0), (126, 20), (114, 34), (112, 62), (118, 70), (118, 98), (104, 104), (102, 142), (118, 146), (136, 154), (144, 168), (142, 186), (130, 198), (112, 203), (72, 203), (69, 250), (74, 318)]
    fan, lobes = [], 7
    for k in range(lobes):
        a0, a1 = [np.pi * (-.045 + 1.09 * q / lobes) for q in (k, k + 1)]
        for q in np.linspace(0, 1, 6)[:-1] if k < lobes - 1 else np.linspace(0, 1, 6):
            a = a0 + (a1 - a0) * q
            r = 104 + 16 * np.sin(np.pi * q) ** .6 + 6 * np.sin(np.pi * (k + q) / lobes)
            fan.append((np.cos(a) * r, 342 + np.sin(a) * r))
    left = [(-a, b) for a, b in right[::-1]]
    q = np.array(right + fan + left) * size
    return q + (y, z0)


def seat_wall(model, rng, y, *, half=243., top=487., x=520.):
    """Large smooth stones around the hole, cut so well that the seat is only there because they are not."""
    line = seat_line(0)
    mid = len(line) // 2
    marble = Stuff(0x5d6f74, 0x6a6f66, vary=(4, .02, .035), line=.5, finish=Finish('Stone'), polished=.55)
    lamp = Stuff(0xe2ad48, vary=(2, .02, .03), line=.6, mottle=.03, glow=.10, finish=Finish('Gold'))
    cuts = [0, 101, 203, line[np.argmax(line[:, 0] * (line[:, 1] > 319))][1], top]
    for s in (-1, 1):
        side = line[:mid + 1] if s > 0 else line[mid:][::-1]
        for a, b in zip(cuts, cuts[1:]):
            inner = [q for q in side if a - .01 <= q[1] <= b + .01]
            if b == top:
                inner = [q for q in side if q[1] >= a - .01] + [np.array([s * 1.2, top])]
                # The crest widens below its middle, so this stone starts under its first lobe.
            outer = [(s * half, b - 1.7), (s * half, a + 1.7)]
            inner = np.array(inner)
            inner[:, 1] = np.clip(inner[:, 1], a + 1.7, b - 1.7)
            if b == top:
                inner[inner[:, 1] < a + 2, 1] = a + 1.7
                inner = inner[:-1] if abs(inner[-2][0]) < 1.5 else inner
            shape = np.concatenate([inner, outer])
            keep = [0] + [k for k in range(1, len(shape)) if np.linalg.norm(shape[k] - shape[k - 1]) > .6]
            plate(model, shape[keep], marble, rng, frame=Frame((x + rng.uniform(-1.5, 1.5), y, 0)), deep=70, bevel=4.5, band=6, split=1)
    # Between its legs stands the wall again.
    a = np.linspace(0, np.pi, 11)
    low = np.concatenate([[(72, 0)], np.column_stack([np.cos(a) * 72, 30 + np.sin(a) * 26]), [(-72, 0)]])
    plate(model, low, marble, rng, frame=Frame((x + 4, y, 0)), deep=60, bevel=4.5, band=6, split=1)
    tube(model, np.column_stack([np.full(len(low), x + 3.), y + low[:, 0], low[:, 1] + 1]), 5, lamp, rng, sides=8)
    # Gold leaf on the edge itself.
    ends = np.concatenate([[[126, -2]], line])
    seg = np.concatenate([ends, [[-126, -2]]])
    out = 7.
    grown = offset(seg, -out)
    grown[0], grown[-1] = seg[0] + (out, 0), seg[-1] - (out, 0)
    m = len(seg)
    front, back = x - 5, x + 66
    p, n, e, quads = [], [], [], []
    for k in range(m - 1):
        a, b, c, d = seg[k], seg[k + 1], grown[k + 1], grown[k]
        w = unit(np.array([b[1] - a[1], -(b[0] - a[0])]))
        for pts, way, edge in (([(front, *a), (front, *b), (front, *c), (front, *d)], (-1, 0, 0), .2), ([(front, *a), (front, *b), (back, *b), (back, *a)], (0, -w[0], -w[1]), .1), ([(front, *d), (front, *c), (x + 6, *c), (x + 6, *d)], (0, *w), .1)):
            quads.append(np.arange(4) + len(p))
            p += pts
            n += [way] * 4
            e += [edge] * 4
    p = np.array(p)
    p[:, 1] += y
    emit(model, p, n, quads, lamp, rng, edge=np.array(e), t=np.full(len(p), .5))


def tower(model, rng, x, y, z0, r, high, stuff, pane, *, sides=8, crest=True, rows=4, glow=1.6):
    """A house of the old city. It stands on its narrow end, and there is still light in it."""
    turned = np.pi / sides
    prof, z = [(r * .62, 0, 0)], 0.
    steps = 3
    for k in range(steps):
        a, b = high * k / steps, high * (k + 1) / steps
        ra, rb = r * (.62 + .34 * k / steps), r * (.62 + .34 * (k + .9) / steps)
        prof += [(ra, a + 2, .2), (rb, b - high * .035, .1), (rb * 1.14, b - high * .025, 1), (rb * 1.14, b - high * .005, 1), (rb * 1.0, b, 0)]
    spun(model, (x, y, z0), (0, 0, 1), prof, stuff, rng, sides=sides, turned=turned, arc=(np.pi * .3, np.pi * 1.7))
    # A dome like a shell, with a point.
    dome = [(r * 1.0, high, 0), (r * 1.06, high + r * .22, .3), (r * .92, high + r * .62, 0), (r * .55, high + r * 1.0, .2), (r * .16, high + r * 1.25, 0), (r * .06, high + r * 1.9, .5), (0, high + r * 2.2, 1)]
    spun(model, (x, y, z0), (0, 0, 1), dome, stuff, rng, sides=16, flutes=8, deep=r * .07, arc=(np.pi * .3, np.pi * 1.7))
    light = Stuff(pane, glow=glow, rough=1, line=0, top=0, vary=(3, .03, .06), mottle=0, wear=0)
    for k in range(rows):
        h = high * (.14 + .80 * k / rows)
        w = r * (.62 + .34 * h / high)
        for a in (np.pi - .62, np.pi, np.pi + .62):
            if rng.random() < .24:
                continue
            q = np.array([np.cos(a), np.sin(a), 0])
            f = Frame(np.array([x, y, z0 + h]) + q * (w * .985), yaw=np.degrees(a) - 180)
            t = high * .055
            plate(model, [(-w * .10, -t), (w * .10, -t), (w * .13, t * .5), (0, t * 1.3), (-w * .13, t * .5)], light, rng, frame=f, deep=3, bevel=.6, band=.4, split=0)


def arcade(model, rng, x, y0, y1, z, stuff, *, high=60., span=80.):
    """A bridge between two houses."""
    count = max(1, int(abs(y1 - y0) / span))
    e = np.linspace(y0, y1, count + 1)
    mason.block(model, (x, (y0 + y1) / 2, z), (16, abs(y1 - y0) / 2, 9), stuff, rng, grain=0, hide=((1, 0, 0),))
    for k in range(count):
        a = np.linspace(0, np.pi, 9)
        half = (e[k + 1] - e[k]) / 2
        m = (e[k] + e[k + 1]) / 2
        arc = np.column_stack([m + np.cos(a) * half * .80, z - 8 - high + np.sin(a) * (high - 14)])
        shape = np.concatenate([[[m + half, z - 8]], [[m + half, z - 8 - high]], arc, [[m - half, z - 8 - high]], [[m - half, z - 8]]])
        plate(model, shape, stuff, rng, frame=Frame((x - 10, 0, 0)), deep=20, bevel=2, band=2, split=0)


def golden_city(rng):
    """Older than the world, and still lit. It goes down into the light in three steps."""
    made = Model('DeepFar18')
    near = Stuff(0x5c4412, 0x4a3a14, vary=(4, .04, .04), line=.7, glow=.30, finish=Finish('Stone'))
    mid = Stuff(0xb4861e, 0x9a7420, vary=(4, .04, .05), line=.6, glow=.62, finish=Finish('Stone'))
    away = Stuff(0xe6b032, vary=(3, .03, .04), line=.4, glow=1.0, finish=Finish('Stone'))
    # The light itself: a sun that hangs under the ground.
    m, h = sight(392, 330, 2650)
    y, z = np.meshgrid(np.linspace(-2400, 2600, 96), np.linspace(-820, 620, 60))
    d = np.hypot((y - m) / 1.25, z - h)
    t = np.clip(1.02 * np.exp(-(d / 620) ** 1.5) + .10, 0, 1)
    # Its rays are broad and few.
    a = np.arctan2(z - h, y - m)
    t = np.clip(t * (1 + .10 * np.sign(np.sin(a * 11)) * np.clip(d / 300 - .4, 0, 1)), 0, 1)
    dye = np.array([linear(0x7a540a), linear(0xe2a41e), linear(0xffec94)])
    k = np.clip(t * 2, 0, 1.9999)
    i, w = k.astype(int), (k % 1)[..., None]
    props.sheet(made, np.stack([np.full_like(y, 2650.), y, z], -1), dye=dye[i] * (1 - w) + dye[i + 1] * w, glow=1.3, wear=0, rough=1)
    spun(made, (2600, m, h), (-1, 0, 0), [(176, -4, 0), (176, 8, .6), (150, 12, 1), (146, 6, 0), (142, 6, 0)], Stuff(0xffeab0, glow=1.7, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0), rng, sides=48)
    # The furthest houses are hardly darker than the light.
    for k, (y0, r, high) in enumerate(((-560, 70, 520), (-430, 52, 640), (-300, 74, 560), (-200, 46, 690), (575, 64, 590), (690, 50, 520), (1000, 70, 560), (1130, 56, 660), (-960, 70, 560), (-1090, 50, 650))):
        q, foot = sight(y0, 0, 2280)
        tower(made, rng, 2280 + rng.uniform(-60, 60), q, foot - 140, r, high, away, 0xfff2cc, rows=3)
    # The palace stands under the sun, and a stair leads up to it.
    q, foot = sight(390, 60, 2320)
    for w, r, high in ((0, 62, 430), (-104, 42, 350), (104, 42, 350), (-186, 36, 260), (186, 36, 260)):
        tower(made, rng, 2320 + abs(w) * .3, q + w, foot - 60, r, high, away, 0xfff2cc, rows=4)
    for k in range(16):
        x = 1020 + 78 * k
        yy, zz = sight(390, -8 + 4.2 * k, x)
        mason.block(made, (x, yy, zz - 14), (38, 86 - 1.5 * k, 13), near if k < 5 else mid, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), light=1)
    for y0, r, high in ((-520, 70, 440), (-392, 50, 330), (-255, 66, 470), (228, 58, 400), (284, 40, 300), (506, 42, 310), (566, 62, 430), (700, 54, 380), (1010, 74, 430), (1150, 60, 500), (-930, 74, 450), (-1080, 56, 520)):
        q, foot = sight(y0, 0, 1720)
        tower(made, rng, 1720 + rng.uniform(-70, 70), q, foot - 120, r, high, mid, 0xffe3a0, rows=4, glow=2.)
    for a, b, h in ((-520, -392, 250), (-392, -255, 190), (506, 566, 220), (228, 284, 200)):
        arcade(made, rng, 1700, sight(a, 0, 1700)[0], sight(b, 0, 1700)[0], sight(0, h, 1700)[1], mid)
    for y0, r, high in ((-540, 74, 300), (-300, 44, 210), (-170, 70, 330), (236, 62, 300), (552, 64, 330), (660, 56, 250), (1000, 80, 330), (1170, 60, 380), (-900, 74, 340), (-1070, 64, 400)):
        q, foot = sight(y0, 0, 890)
        tower(made, rng, 890 + rng.uniform(-40, 40), q, foot - 70, r * .88, high * .9, near, 0xffc766, rows=4, glow=2.2)
    return made


def layer18(rng):
    y, half, top = 387, 222, 476
    hole = Opening(y, lambda z, pad: half + pad if z < top + pad else None, top)
    door = gate(-350, 146, 250)
    side = [gate(-1010, 110, 250), gate(1085, 110, 250)]
    gilt = Stuff(0xb07f35, 0x8c6a34, vary=(3, .03, .04), line=.5, finish=Finish('Gold'))
    hall = base(18, rng, [hole, door, *side], line=gilt)
    seat_wall(hall, rng, y)
    portal(hall, rng, -350, 146, 250, band=54)
    for o in side:
        portal(hall, rng, o.y, 110, 250)
    crown(hall, rng, 540)
    for q in (-850, -585, -110, 668, 885):
        column(hall, rng, (482, q, 0), band=gilt, shells=3)
    # The last two of the guard stand in the door. They look at the root and not at the city.
    for q, turned in ((-446, 12), (-254, -12)):
        sentry(hall, rng, (548, q, 0), yaw=turned, size=1.50, shells=3, trim=gilt, metal=Stuff(0x2f4844, 0x3b3a26, line=.5, finish=Finish('Bronze')), cloth=Stuff(0x34434a, finish=Finish('Stone')), light=.7)
    # Three steps lead up to the seat that is not there.
    for k, (d, w, h) in enumerate(((470, 176, 7), (492, 156, 16))):
        for s in (-1, 0, 1):
            mason.block(hall, (d + 24, y + s * w * .667, h - 6), (30, w / 3 - 2, 10), TRIM, rng, hide=((1, 0, 0), (0, 0, -1)), bevel=4)
    # The oldest seals glow faintly.
    for q in (-718, 776):
        sign(hall, rng, (520, q, 350), 46, ring=gilt, hot=True)
    for q, r in ((-150, 30), (636, 46)):
        coral(hall, rng, (450, q, 0), r, arms=4)
    weeds(hall, rng, ((500, 760, 4, 150), (505, -700, 4, 150)))
    fringe(hall, rng)
    return hall, golden_city(rng)


# ── Light ──────────────────────────────────────────────────────────────────

def beam(at, through, candela, wide, color=0xb6fff0, soft=9):
    """Light from the far room, with a sharp edge, so that it can draw what it passes."""
    return Lamp(at, color, candela * rig.BALL, soft, 'SPOT', aim=np.subtract(through, at), shape=(np.radians(2 * wide), .25), role='K')


def lights(layer):
    lamps = [rig.key('reach', .42, at=(400, -300, 612), aim=(-60, 10, 20)), rig.card('reach')] + [rig.lantern('reach', (66, y, 205)) for y in (-172, 172)]
    if layer == 13:
        # A second beam comes through the bars and lays their shadows on the floor.
        lamps += [beam((1010, 492, 575), (612, 387, 318), 1500, 23), rig.window('reach', 387, 240, 290, 300)]
        lamps += [rig.window('reach', -336, 200, 210, 360, .6), rig.window('reach', 1080, 180, 200, 320, .8)]
        lamps += [rig.torch('reach', (380, 172, 330), .5)]
    elif layer == 14:
        lamps += [beam((980, 470, 560), (590, 387, 262), 2600, 25, soft=5), rig.window('reach', -402, 130, 230, 220, 1.2), rig.window('reach', -402, 340, 200, 60, 1.), rig.window('reach', 1080, 180, 210, 300, .8)]
        lamps += [Lamp((360, 330, 330), 0x8ff7e4, 5 * rig.BALL, 12, role='F'), rig.torch('reach', (380, 76, 330), .5)]
    elif layer == 15:
        lamps += [beam((1240, 320, 450), (600, 420, 205), 850, 19, soft=5), beam((1150, -470, 760), (560, -355, 300), 330, 22, soft=5)]
        lamps += [rig.window('reach', 387, 210, 280, 380, .7), rig.window('reach', -355, 270, 380, 260, .45), rig.window('reach', 1080, 230, 130, 260, .5), rig.torch('reach', (380, 76, 330), .4)]
    elif layer == 16:
        lamps[0] = rig.key('reach', .30, at=(400, -300, 612), aim=(-60, 10, 20))
        # The only light on the seat comes out of the pool under it.
        lamps += [beam((398, 387, 10), (455, 387, 330), 90, 38, soft=8), rig.window('reach', 387, 250, 300, 360, .75, shadow=True), rig.window('reach', -372, 270, 210, 300, .8), rig.window('reach', 1085, 280, 180, 280, .6), rig.torch('reach', (380, 76, 330), .35)]
    elif layer == 17:
        lamps[0] = rig.key('reach', .40, at=(400, -300, 612), aim=(-60, 10, 20))
        lamps += [beam((760, 500, 420), (515, 412, 250), 3600, 48, soft=2), beam((1040, -380, 520), (560, -350, 268), 330, 20, soft=5)]
        lamps += [rig.window('reach', -350, 262, 260, 260, .8), rig.window('reach', 1085, 210, 200, 300, .6), Lamp((330, 330, 250), 0x9ff0e0, 7 * rig.BALL, 14, role='F'), rig.torch('reach', (380, 76, 330), .35)]
    elif layer == 18:
        lamps[0] = rig.key('reach', .30, at=(400, -300, 612), aim=(-60, 10, 20))
        # The light of the city lays the seat on the floor, as large as it once was.
        lamps += [beam((1150, 226, 900), (545, 380, 235), 10500, 26, color=SUN, soft=2), beam((1090, -330, 620), (560, -350, 215), 850, 24, color=SUN, soft=5)]
        lamps += [rig.window('reach', 387, 230, 200, 420, 2.2, color=SUN), rig.window('reach', -350, 210, 270, 380, 1.6, color=SUN), rig.window('reach', 1085, 210, 200, 300, 1.2, color=SUN)]
        lamps += [Lamp((250, 62, 90), SUN, 9 * rig.BALL, 20, role='C')]
    return lamps


def build(layer):
    rng = np.random.default_rng(1300 + layer)
    hall, far = {13: layer13, 14: layer14, 15: layer15, 16: layer16, 17: layer17, 18: layer18}[layer](rng)
    return dict(hall=hall, far=far, lamps=lights(layer))

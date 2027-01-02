"""Layers 19 to 25. A place that was built for somebody larger, and that knows us already.

Slate cut in blocks as high as a man, doors inside doors, and paving that runs
in rings around the shaft like the rings around a stone that fell into water.
"""
import numpy as np

from fabrics import Fabric, Finish

from . import mason, noise, props, rig, shell, works
from .kit import Clay, Lamp, Model, Paint, box, capsule, linear, mix, ramp, spin, step
from .mason import Stuff, Textile


def slate(*colors, rough=.86, **style):
    # Mason uses the polish to distinguish bevels from the rest of the block.
    # Keep the old values through Hall.join, including the smooth name strip
    # and the black recesses merged into the inverted piers.
    return Stuff(*colors, finish=Finish('Stone'), polished=rough, **style)


WALL = slate(0x5c6578, 0x6b6a6e, vary=(6, .02, .04), line=.32, top=.24)       # Slate, with an odd warm block.
DEEP = slate(0x434b5e, 0x4c4c57, vary=(6, .02, .035), line=.34)               # The courses near the floor.
TRIM = slate(0x848ea4, 0x8b8a8e, line=.34, vary=(4, .015, .035))              # Dressed stone.
RIM = slate(0x6f798e, 0x77767c, line=.32, vary=(4, .02, .04))
SLAB = slate(0x373e4e, 0x414452, rough=.50, top=.14, vary=(6, .02, .03))
INLAY = slate(0x5b657a, rough=.46, top=.12, vary=(4, .015, .03), line=.30)    # Thin pale rings in the floor.
ROCK = Stuff(0x3c4354, 0x474753, vary=(6, .02, .04), finish=Finish('Rock'))
SOIL = Stuff(0x191d27, vary=(2, .01, .01), finish=Finish('Soil'))
IRON = Stuff(0x3b404c, line=.6, vary=(4, .02, .03), finish=Finish('Iron'))
BLACK = slate(0x0c0f16, rough=1, vary=(0, 0, 0), line=0, top=0, mottle=0, warm=0)
MORTAR = 0x161a24
MINT = 0x63d9ad
EDGES = (-1180., -744., -248., 248., 744., 1180.)
DOOR = 350.  # Every hall has this door, and the interface writes our names on its lintel, around Z 306.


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
    Model.join(model, *faces, point=p, normal=n, dye=dye, rough=np.clip(stuff.rough - .08 * (edge > .9), .05, .98), metal=stuff.metal, glow=stuff.glow if glow is None else glow,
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


def slab(model, outline, z, stuff, rng, **how):
    """A stone in the floor, from its outline as (x, y)."""
    f = Frame((0, 0, z))
    f.turned = np.array([[0, 0, 1.], [0, 1, 0], [-1, 0, 0]])
    outline = np.asarray(outline, np.float64)[:, ::-1]
    outline = outline[[np.hypot(*(outline[i] - outline[i - 1])) > 2.5 for i in range(len(outline))]]
    if len(outline) > 2:
        plate(model, outline, stuff, rng, frame=f, **how)


def clip(outline, way, reach):
    """What is left of an outline on the near side of a line."""
    side = outline @ np.asarray(way, np.float64) - reach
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


def area(shape):
    x, y = shape.T
    return abs(float(x @ np.roll(y, -1) - y @ np.roll(x, -1))) / 2


def sight(y, z, x, eye=(-2603., 70., 707.)):
    """What lies at depth x behind the point (y, z) of the back wall."""
    t = (x - eye[0]) / (560 - eye[0])
    return eye[1] + (y - eye[1]) * t, eye[2] + (z - eye[2]) * t


def flipped(model, made, y=0., z=0., x=0.):
    """Join another model, turned half around the X axis: its floor becomes a ceiling."""
    made.parts['order'] = [0 * v for v in made.parts['order']]
    half = np.array([1, -1, -1], np.float32)
    model.merge(made, lambda p, n: (p * half + np.array([x, y, z], np.float32), n * half))


class Sculpt:
    """Clay in the frame of what is sculpted. Its front looks to minus x."""
    def __init__(self, clay, frame):
        self.c, self.f = clay, frame

    def local(self, p):
        return ((p - self.f.at) @ self.f.turned) / self.f.size

    def put(self, shape, middle, reach, part=0, melt=3., gone=False):
        m, r, size = self.f(middle), np.linalg.norm(reach) * self.f.size, self.f.size
        if gone:
            self.c.cut(lambda p: (shape(self.local(p)) * size).astype(np.float32), m - r, m + r, None if part == 0 else part, melt * size)
        else:
            self.c.add(lambda p: (shape(self.local(p)) * size).astype(np.float32), m - r, m + r, part, melt * size)

    def ball(self, middle, half, part=0, melt=3., gone=False, turn=(0, 0, 0)):
        middle, half = np.array(middle, np.float32), np.array(half, np.float32)

        def shape(q):
            q = spin(q - middle, *turn) if any(turn) else q - middle
            k = np.linalg.norm(q / half, axis=-1)
            return (k - 1) * half.min() * np.clip(k, .5, 1)
        self.put(shape, middle, [half.max()] * 3 if any(turn) else half, part, melt, gone)

    def bar(self, points, radii, part=0, melt=3., gone=False):
        radii = np.broadcast_to(radii, len(points))
        for a, b, ra, rb in zip(points, points[1:], radii, radii[1:]):
            a, b = np.array(a, np.float32), np.array(b, np.float32)
            self.put(lambda q, a=a, b=b, ra=ra, rb=rb: capsule(q, a, b, ra, rb), (a + b) / 2, np.abs(b - a) / 2 + max(ra, rb), part, melt, gone)

    def block(self, middle, half, r=2., part=0, turn=(0, 0, 0), melt=1.5, gone=False):
        middle = np.array(middle, np.float32)
        self.put(lambda q: box(spin(q - middle, *turn), half, min(r, min(half) * .9)), middle, half, part, melt, gone)

    def cone(self, middle, low, high, tall, part=0, melt=2., flat=1., folds=0, deep=0., gone=False):
        """A stump around z, `flat` in depth. Folds run down in it."""
        middle = np.array(middle, np.float32)

        def shape(q):
            q = q - middle
            t = np.clip(q[..., 2] / tall + .5, 0, 1)
            r = low + (high - low) * t
            a = np.arctan2(q[..., 1], -q[..., 0] / flat)
            if folds:
                r = r - deep * (1 - t) * (.5 + .5 * np.cos(a * folds))
            d = (np.hypot(q[..., 0] / flat, q[..., 1]) - r) * .86 * min(flat, 1)
            return np.maximum(d, np.abs(q[..., 2]) - tall / 2)
        self.put(shape, middle, (max(low, high) * flat, max(low, high), tall / 2), part, melt, gone)


GEAR = ('Vanguard', 'Scout', 'Arcanist', 'Medic', 'Saboteur')

# The travellers share five dyes. Some of their gear borrows a colour
# from another surface. Keep the old part number for both colour hashes.
OUTFIT = (Fabric('MilledWool'), Finish('Leather'), Finish('Iron'), Finish('Skin'), Finish('Crystal'))
STAVE, PICK_HANDLE, BOWSTRING, ARROWS, LINEN, FUSE = 1001, 1002, 2001, 3001, 3002, 3003
EQUIPMENT = {STAVE: Finish('Wood'), PICK_HANDLE: Finish('Wood', axis='x'), BOWSTRING: Fabric('Cord'),
             ARROWS: Finish('Wood'), LINEN: Fabric('WashedLinen'), FUSE: Fabric('Cord')}
EQUIPMENT_DYES = {part: part // 1000 * 1000 for part in EQUIPMENT}


def comrade(s, kind, look=0., *, dressed=False):
    """One of our five classes, 180 units high. Parts: 0 cloth, 1 leather, 2 metal, 3 skin, 4 light."""
    cloth, hide, iron, skin, light = 0, 1000, 2000, 3000, 4000
    wood = STAVE if dressed else hide
    robe = kind in ('Arcanist', 'Medic')
    if robe:
        s.cone((2, 0, 50), 34, 20, 94, cloth, folds=9, deep=7, flat=.86)
        for y in (-13, 13):
            s.ball((-26, y, 6), (13, 9, 7), hide, 1)
    else:
        for y in (-1, 1):
            s.block((-5, y * 17, 7), (18, 10.5, 8), 5, hide)
            s.bar([(4, y * 17, 14), (2, y * 15.5, 44), (2, y * 11, 78)], (10, 11.5, 13), hide if kind != 'Vanguard' else iron, 2)
            s.block((-1, y * 16.5, 33), (13.5, 12.5, 4.5), 3, iron if kind == 'Vanguard' else hide)
        s.cone((2, 0, 78), 29, 21, 34, cloth, folds=7, deep=5, flat=.84)
    # Trunk, belt and chest.
    broad = 1.16 if kind == 'Vanguard' else 1.
    s.ball((3, 0, 114), (19, 25 * broad, 29), cloth if kind != 'Vanguard' else iron, 4)
    s.ball((-2, 0, 124), (19, 27 * broad, 18), cloth if kind != 'Vanguard' else iron, 5)
    s.cone((3, 0, 95), 22.5, 22.5, 8, hide, flat=.86, melt=.5)
    s.block((-17, 0, 95), (3, 6, 6), 1.5, iron, melt=.5)
    # Head, bigger than life, with a plain and tired face.
    a = np.radians(look)
    turned = lambda p: (np.cos(a) * p[0] - np.sin(a) * p[1], np.sin(a) * p[0] + np.cos(a) * p[1], p[2])
    s.bar([(3, 0, 134), (0, 0, 146)], 9, skin, 2)
    s.ball((-1, 0, 157), (15.5, 14.5, 18), skin, 1)
    s.ball(turned((-15, 0, 155)), (5, 3.8, 6), skin, 2)
    s.ball(turned((-11, 0, 143)), (7, 8, 5), skin, 3)
    for y in (-1, 1):
        s.ball(turned((-15, y * 6.6, 159)), (4.5, 4, 2.8), skin, 1, True)
        s.bar([turned((-14.4, y * 2, 163.5)), turned((-12.5, y * 11.5, 163))], (2.5, 2), skin, 1)
    arm = lambda y, elbow, hand, r=9.: (s.bar([(3, y * 29 * broad, 131), elbow, hand], (r + 1, r, r - 1.6), cloth if kind != 'Vanguard' else iron, 3),
                                        s.bar([np.add(np.multiply(elbow, .35), np.multiply(hand, .65)), hand], (r + .6, r - .2), hide, 1), s.ball(hand, (8.6, 8.2, 8.2), skin, 1.5))
    if kind == 'Vanguard':
        arm(-1, (4, -45, 106), (-24, -34, 92)), arm(1, (0, 47, 108), (-22, 36, 98))
        for y in (-1, 1):
            s.ball((2, y * 35, 136), (18, 16, 13), iron, 1.5)
            s.ball((1, y * 40, 127), (17, 13, 9), iron, .8)
        # Helmet with a crest, a tall shield and a sword that rests on its point.
        s.ball((0, 0, 163), (18.5, 17.5, 17), iron, 0)
        s.ball((-1, 0, 150), (18, 16, 16), iron, 2)
        s.block(turned((-18, 0, 160)), (9, 11, 3), .5, 0, (-look, 0, 0), 0, True)
        s.block(turned((-18, 0, 149)), (9, 2.7, 11), .5, 0, (-look, 0, 0), 0, True)
        s.block((5, 0, 183), (19, 4.4, 8), 3, iron, (-look, -8, 0))
        s.block((9, 0, 192), (15, 3.4, 6), 2.6, iron, (-look, -14, 0))
        s.block((-34, -38, 62), (4.5, 25, 48), 4, iron, (6, -5, 0))
        s.block((-38.4, -38.5, 62), (3.2, 18, 41), 3, hide, (6, -5, 0), .5)
        s.ball((-42, -39, 66), (6, 9, 9), iron, 1)
        s.block((-30, 37, 48), (2.6, 6.4, 46), 1.8, iron, (0, 0, 2))
        s.block((-30, 36, 95), (4, 19, 3.4), 2, iron)
        s.bar([(-30, 36, 95), (-30, 35.4, 116)], 3.4, hide, .5)
        s.ball((-30, 35, 119), (5, 5, 5), iron, .5)
    elif kind == 'Scout':
        arm(-1, (4, -42, 104), (-16, -44, 84)), arm(1, (6, 40, 104), (-14, 30, 90))
        # Hood and cloak, a bow as tall as the shoulder, arrows on the back.
        s.ball((3, 0, 161), (20.5, 19, 21), cloth, 2)
        s.ball(turned((-19, 0, 155)), (20, 11.5, 14), 0, .8, True)
        s.bar([(16, 0, 172), (25, 0, 164)], (8, 3), cloth, 5)
        s.cone((11, 0, 104), 33, 24, 74, cloth, folds=8, deep=5, flat=.62)
        s.cone((2, 0, 136), 27, 18, 15, cloth, flat=.9, melt=4)
        t = np.linspace(-1, 1, 9)
        s.bar([(-20 + 0 * q, -46 - 15 * (1 - q * q) + 13 * abs(q) ** 6, 84 + 62 * q) for q in t], 3.2 - 1.3 * np.abs(t), wood, .6)
        s.bar([(-20, -33, 22), (-20, -33, 146)], 1.3, BOWSTRING if dressed else iron, 0)
        s.bar([(21, 14, 98), (25, 26, 150)], 8, hide, 1)
        for y in (-4, 1, 5):
            s.bar([(24, 24 + y, 146), (26, 28 + y, 168)], 2, ARROWS if dressed else skin, 0)
    elif kind == 'Arcanist':
        arm(-1, (0, -41, 108), (-27, -22, 108)), arm(1, (2, 42, 106), (-24, 40, 100))
        s.cone((-18, 25, 97), 12, 9, 14, cloth, melt=4)
        # A hood that ends in a point, a mantle, and a staff with a light in its claws.
        s.ball((3, 0, 161), (20, 18.5, 20), cloth, 2)
        s.ball(turned((-19, 0, 154)), (20, 10.6, 14), 0, .8, True)
        s.bar([(5, 0, 174), (12, 0, 190), (22, 0, 197)], (12, 6, 2.6), cloth, 5)
        s.cone((3, 0, 131), 34, 20, 20, cloth, flat=.86, melt=3, folds=10, deep=3)
        s.bar([(-24, 43, 2), (-24, 40, 176)], (3.4, 3), wood, .4)
        for q in range(3):
            c, d = np.cos(q * 2.09), np.sin(q * 2.09)
            s.bar([(-24, 40, 174), (-24 + 10 * c, 40 + 10 * d, 185), (-24 + 7 * c, 40 + 7 * d, 200)], (3, 2.8, 1.6), wood, .6)
        s.ball((-24, 40, 190), (7, 7, 7), light, 0)
    elif kind == 'Medic':
        arm(-1, (2, -41, 105), (-25, -30, 100)), arm(1, (2, 40, 104), (-25, 25, 112))
        # A cap, a bag at the hip with a mark on it, a lamp that is held up, and a scarf.
        s.ball((2, 0, 166), (17.5, 16.8, 13), cloth, .8)
        s.cone((1, 0, 163), 18.6, 18.2, 6, hide, melt=.6)
        s.cone((0, 0, 140), 21, 15, 12, cloth, flat=.9, melt=2, folds=6, deep=2)
        s.bar([(6, -20, 138), (-19, 6, 116), (-10, 27, 92)], 3, hide, .5)
        s.block((-8, 35, 80), (15, 11, 13), 4, hide)
        s.block((-9, 36.6, 88), (16, 12, 6), 3, hide)
        linen = LINEN if dressed else skin
        s.block((-24.5, 35, 79), (2, 2.4, 7.5), .8, linen), s.block((-24.5, 35, 79), (2, 7.5, 2.4), .8, linen)
        s.bar([(-29, -30, 100), (-31, -30, 88)], 1.8, iron, .5)
        s.cone((-31, -30, 84), 9, 5, 6, iron, melt=.4), s.cone((-31, -30, 62), 9, 9, 4, iron, melt=.4)
        s.ball((-31, -30, 73), (7, 7, 9), light, 0)
        s.cone((-14, 0, 50), 13, 11, 78, linen, flat=1.2, melt=.6)
    else:
        arm(-1, (4, -42, 104), (-24, -20, 90)), arm(1, (2, 44, 110), (-10, 38, 134), 10)
        # Short coat, goggles on the brow, a keg against the chest, and a pick over the shoulder.
        s.ball((2, 0, 167), (17.6, 17, 11), hide, .8)
        s.cone((0, 0, 162), 18.6, 18.4, 5, hide, melt=.4)
        for y in (-1, 1):
            s.ball(turned((-17, y * 7.4, 168)), (5, 6.6, 6.6), iron, .4)
            s.ball(turned((-21, y * 7.4, 168)), (3, 4.4, 4.4), light, 0)
        s.ball(turned((-13, 0, 142)), (8, 11, 8), hide, 1.5)
        s.cone((-28, -4, 101), 17, 17, 36, wood, melt=.4)
        s.ball((-28, -4, 101), (19.4, 19.4, 16), wood, .8)
        for z in (90, 112):
            s.cone((-28, -4, z), 20, 20, 4, iron, melt=.3)
        s.bar([(-28, -4, 119), (-30, -2, 127), (-34, 3, 130)], 1.8, FUSE if dressed else skin, .3)
        s.bar([(-32, 38, 128), (30, 36, 158)], 3.4, PICK_HANDLE if dressed else hide, .4)
        s.bar([(24, 8, 140), (27, 24, 156), (28, 36, 160), (27, 50, 154), (24, 66, 138)], (2, 4.4, 6, 4.4, 2), iron, .6)


# ── What the builders left ─────────────────────────────────────────────────

ROWS = (0, 96, 206, 282, 344, 452, 540)


class Opening:
    """A hole in a wall. `shape(z, pad)` gives its two edges at a height, or None."""
    def __init__(self, shape, low, high):
        self.shape, self.low, self.high = shape, low, high

    def span(self, z, pad=0.):
        return self.shape(z, pad) if self.low - pad < z < self.high + pad else None

    def inside(self, y, z, pad=0.):
        ends = np.array([self.span(float(c), pad) or (9e9, 9e9) for c in np.ravel(z)]).reshape(*np.shape(z), 2)
        return (y > ends[..., 0]) & (y < ends[..., 1])


def gate(y, half, top, *, lean=12., foot=-40.):
    """Sides that lean towards each other, and a flat top."""
    def shape(z, pad):
        h = half - lean * np.clip(z / top, 0, 1) + pad
        return y - h, y + h
    return Opening(shape, foot, top)


def stair(steps):
    """An opening that changes its width from course to course: (from, to, left edge, right edge)."""
    def shape(z, pad):
        for a, b, y0, y1 in steps:
            if a <= z < b:
                return y0 - pad, y1 + pad
        a, b, y0, y1 = steps[0] if z < steps[0][0] else steps[-1]
        return y0 - pad, y1 + pad
    return Opening(shape, steps[0][0], steps[-1][1])


def masonry(model, rng, x, holes=(), *, rows=ROWS, y0=-1180., y1=1180., long=(130, 285), deep=46., gap=5., proud=7., pad=15., stuffs=(DEEP, WALL), dark=100., gone=0., knobs=.16, fade=(.92, 1.04), **how):
    """Blocks as high as a man, set so well that nobody needed mortar. They are cut to fit the openings."""
    how = {'bevel': 7.5, 'inset': 7., 'grain': 44, 'wonky': (0, .012, .018), 'bite': (.10, .19), **how}
    for z0, z1 in zip(rows, rows[1:]):
        a, b, h = z0 + gap / 2, z1 - gap / 2, z1 - z0
        ends = [((y0 - rng.uniform(0, 90),) * 2, None)]
        spans = []
        for o in holes:
            low, high, middle = (o.span(q, pad) for q in (a, b, (a + b) / 2))
            if middle is None:
                continue
            spans.append((low or middle, high or middle))
        for low, high in sorted(spans, key=lambda s: s[0][0]):
            ends[-1] = (ends[-1][0], (low[0], high[0]))
            ends.append(((low[1], high[1]), None))
        ends[-1] = (ends[-1][0], (y1, y1))
        for (a0, a1), (b0, b1) in ends:
            size = (b0 + b1 - a0 - a1) / 2
            if min(b0 - a0, b1 - a1) < 9:
                continue
            w = []
            while sum(w) < size:
                w.append(rng.uniform(*long) * (.62 + .38 * h / 100))
            if len(w) > 1 and sum(w) - size > .45 * w[-1]:
                w.pop()
            at = np.concatenate([[0], np.cumsum(w)]) / sum(w) * size
            low, high = (a0 + a1) / 2 + at + rng.normal(0, 2.4, len(at)), (a0 + a1) / 2 + at + rng.normal(0, 2.4, len(at))
            low[0], high[0], low[-1], high[-1] = a0, a1, b0, b1
            for k in range(len(w)):
                if rng.random() < gone:
                    continue
                f = x + rng.normal(0, .5) * proud
                turned = rng.normal(0, .010, 2)
                corners = np.array([(f + d, (q[k] + gap / 2) if s < 0 else (q[k + 1] - gap / 2), zz) for d in (0, deep) for s in (-1, 1) for q, zz in ((low, a), (high, b))])
                mid = corners.mean(0)
                corners[:, 0] += (corners[:, 1] - mid[1]) * turned[0] + (corners[:, 2] - mid[2]) * turned[1]
                light = fade[0] + (fade[1] - fade[0]) * mid[2] / 540
                mason.hew(model, corners, stuffs[int(mid[2] > dark)], rng, light=light, chips=int(rng.random() < .30), **how)
                if rng.random() < knobs and h > 90 and low[k + 1] - low[k] > 130:
                    # Two knobs are left from lifting it.
                    for s in (-1, 1):
                        mason.block(model, (f - 3, mid[1] + s * (low[k + 1] - low[k]) * .27, a + h * .26), (7, 9, 7), stuffs[int(mid[2] > dark)], rng, bevel=3.4, inset=0, grain=0, chips=0, light=light)


def mortar(model, x, holes=(), *, dye=MORTAR, pad=9., low=-6., high=640., step=12.):
    """The dark behind the joints, in five parts. Every second one lies a little deeper, or `Model.divide` would take them for one piece."""
    for k, (y0, y1) in enumerate(zip(EDGES, EDGES[1:])):
        y, z = np.meshgrid(np.linspace(y0, y1, int((y1 - y0) / step) + 1), np.linspace(low, high, int((high - low) / step) + 1))
        keep = np.ones_like(y, bool)
        for o in holes:
            keep &= ~o.inside(y, z, pad)
        ok = keep[:-1, :-1] & keep[1:, :-1] & keep[:-1, 1:] & keep[1:, 1:]
        i = np.arange(y.size).reshape(y.shape)
        quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1)[ok]
        used, back = np.unique(quads, return_inverse=True)
        at = np.stack([np.full_like(y, x + k % 2), y, z], -1).reshape(-1, 3)[used]
        model.join(np.zeros((0, 3), int), back.reshape(-1, 4), point=at, normal=(-1, 0, 0), dye=np.tile(linear(dye), (len(at), 1)), polished=.95, wear=1., finish=Finish('Stone'))


def doorway(model, rng, y, half, top, *, x=520., band=50., deep=62., lean=12., head=62., over=16., foot=0., stuff=TRIM, cap=True, joints=None, **how):
    """Two or three stones on each side that lean together, and one great stone across them."""
    how = {'bevel': 7., 'inset': 6., 'grain': 44, 'wonky': (0, .01, .01), 'bite': (.08, .16), **how}
    inner = lambda z: half - lean * (z - foot) / max(top - foot, 1)
    for s in (-1, 1):
        cuts = [foot, *(joints or [foot + (top - foot) * q + rng.uniform(-12, 12) for q in ((.42,) if top - foot < 240 else (.30, .66))]), top]
        for a, b in zip(cuts, cuts[1:]):
            f, w = x + rng.uniform(-3, 3), band * rng.uniform(.96, 1.06)
            edge = [(inner(z), inner(z) + w) for z in (a, b)]
            corners = [(f + d, y + s * edge[k][q], z) for d in (0, deep) for q in ((0, 1) if s > 0 else (1, 0)) for k, z in ((0, a + 2), (1, b - 2))]
            mason.hew(model, corners, stuff, rng, chips=int(rng.random() < .25), **how)
    if not head:
        return
    w = inner(top) + band + over
    mason.hew(model, [(x - 9 + d, y + s * w * (1 if z == 0 else 1.03), top + (2 if z == 0 else head)) for d in (0, deep + 9) for s in (-1, 1) for z in (0, 1)], stuff, rng, chips=1, **how)
    if cap:
        mason.hew(model, [(x - 20 + d, y + s * (w + 14), top + head + 2 + z * 17) for d in (0, deep + 20) for s in (-1, 1) for z in (0, 1)], stuff, rng, chips=1, **{**how, 'bevel': 5, 'inset': 0})


def nested(model, rng, y, half, top, count, *, x=520., step=46., shrink=.80, stuffs=(TRIM, WALL, DEEP), light=.95, first=0, drift=None, **how):
    """The same door inside the door, and again. Returns the half width and the height of the last one."""
    for k in range(first, count):
        s = shrink ** k
        less = half * s
        band = 50. if k == 0 else max(half * shrink ** (k - 1) - less, 16) + 12
        dy = 0 if drift is None else drift[k]
        doorway(model, rng, y + dy, less, top * s, x=x + k * step, band=band, deep=step + 14, lean=12 * s, head=62 if k == 0 else top * shrink ** (k - 1) - top * s + 14, over=16 if k == 0 else 10, stuff=stuffs[min(k, len(stuffs) - 1)],
                cap=k == 0, light=light ** k, **({'chips': 0} if False else {}), **{**how, 'bevel': max(7. - 1.2 * k, 3), 'inset': max(6. - k, 0)})
        # A step up into each of them.
        mason.block(model, (x + k * step + step / 2 + 6, y + dy, 1.5 + 4 * k), (step / 2 + 8, less + 6, 5), stuffs[min(k, len(stuffs) - 1)], rng, bevel=3, inset=0, chips=0, hide=((0, 0, -1), (1, 0, 0)), light=light ** k)
    return half * shrink ** (count - 1), top * shrink ** (count - 1)


def corbels(model, rng, y, steps, outer, *, x=520., deep=62., stuff=TRIM, light=1.):
    """Stones that come closer to each other from course to course: (from, to, half width, and how far they reach out)."""
    for k, (z0, z1, half, *reach) in enumerate(steps):
        outer = reach[0] if reach else outer
        for s in (-1, 1):
            f = x - 5 * k + rng.uniform(-2, 2)
            a, b = sorted((y + s * half, y + s * (outer + rng.uniform(-4, 6))))
            mason.block(model, (f + deep / 2, (a + b) / 2, (z0 + z1) / 2), (deep / 2 + 2 * k, (b - a) / 2 - 1.5, (z1 - z0) / 2 - 1.8), stuff, rng, wonky=(0, .008, .012), bevel=6.5, inset=6, grain=44, bite=(.08, .16), chips=int(rng.random() < .3), light=light * .98 ** k)


def seal(model, rng, at, r, *, rings=3, stuff=TRIM, turn=0., eye=None):
    """The mark of the place: a square in a square in a square, each a step deeper."""
    f = Frame(at, roll=turn)
    for k in range(rings):
        a, b = r * (1 - k / rings), r * (1 - (k + .72) / rings)
        d = 5. * k
        for q in range(4):
            g = f.then(roll=90 * q)
            corners = [g((d + e, s * w, z)) for e in (0, 12) for s in (-1, 1) for z, w in ((b, b), (a, a))]
            mason.hew(model, corners, stuff, rng, bevel=min(3.4, (a - b) * .24), inset=0, grain=0, chips=0, wonky=(0, 0, 0), light=.94 ** k, hide=())
    cut(model, f, (14, 0, 0), (3, r * .9, r * .9), BLACK, rng, bevel=0, inset=0, grain=0)
    if eye is not None:
        w = r * .28 / rings * .9
        cut(model, f, (9, 0, 0), (3, w, w), eye, rng, bevel=w * .3, inset=0, grain=0, spin=(0, 0, 45))


def pier(model, rng, y, *, x=486., wide=46., high=540., stuff=WALL, trim=TRIM, mark=True, deep=40., lean=.16, broken=0., light=1.):
    """Three blocks on top of each other, on a foot of two steps, under a head of three."""
    how = dict(bevel=7, inset=6.5, grain=44, bite=(.10, .18), light=light)
    for z0, z1, w in ((0, 24, 1.34), (24, 44, 1.17)):
        mason.block(model, (x + 6, y, (z0 + z1) / 2), (deep * w, wide * w, (z1 - z0) / 2 - 1), DEEP if z0 == 0 else trim, rng, wonky=(0, .01, .03), chips=int(rng.random() < .4), **{**how, 'inset': 0, 'bevel': 5})
    top = high - 96
    cuts = [44, 44 + (top - 44) * rng.uniform(.30, .38), 44 + (top - 44) * rng.uniform(.64, .72), top]
    size = lambda z: 1 - lean * (z - 44) / (top - 44)
    for k, (a, b) in enumerate(zip(cuts, cuts[1:])):
        if broken and b > top * broken:
            if a < top * broken:
                corners = [(x + d * deep * size(q), y + s * wide * size(q), q) for d in (-1, 1) for s in (-1, 1) for q in (a + 2, a + (b - a) * rng.uniform(.3, .8))]
                mason.hew(model, corners, stuff, rng, chips=2, wonky=(0, .01, 0), **how)
            return
        corners = [(x + d * deep * size(q), y + s * wide * size(q), q) for d in (-1, 1) for s in (-1, 1) for q in (a + 2, b - 2)]
        mason.hew(model, corners, stuff if k else DEEP, rng, chips=int(rng.random() < .35), wonky=(0, .012, .01), **how)
    if mark:
        z = (cuts[2] + cuts[3]) / 2
        seal(model, rng, (x - deep * size(z) - 5, y, z), wide * size(z) * .62, stuff=trim)
    for z0, z1, w in ((top, top + 28, .98), (top + 28, top + 60, 1.20), (top + 60, high, 1.46)):
        mason.block(model, (x, y, (z0 + z1) / 2), (deep * w, wide * w, (z1 - z0) / 2 - 1.2), trim, rng, wonky=(0, .01, .03), chips=int(rng.random() < .35), **{**how, 'inset': 5, 'bevel': 5.5})


def cornice(model, rng, *, x=512., stuff=TRIM, skip=None):
    """The ceiling comes to meet the hall in three steps."""
    for k, (z0, z1, f) in enumerate(((540, 572, x), (572, 606, x - 27), (606, 642, x - 56))):
        y = -1180. - rng.uniform(0, 120)
        while y < 1180:
            w = rng.uniform(150, 270)
            # The highest step stays over an opening, only further back. Otherwise the storey above would look through it.
            gone = bool(skip and skip(y + w / 2, k))
            if not gone or k == 2:
                mason.block(model, (f + 45 + 62 * gone, y + w / 2, (z0 + z1) / 2), (45, w / 2 - 3.4, (z1 - z0) / 2 - 1.6), (WALL, stuff, WALL)[k], rng, spin=(rng.normal(0, .3), 0, rng.normal(0, .25)), wonky=(0, .008, .03), bevel=6, inset=5, grain=50,
                            chips=int(rng.random() < .3), light=(.98, .92, .82)[k])
            y += w


def rings(model, rng, *, slab_=SLAB, inlay=INLAY, middle=(30., 0.), low=-268., high=640.):
    """Paving that runs around the shaft, as if something had once fallen into it."""
    middle = np.asarray(middle)
    r = 210.
    for k, wide in enumerate((92, 24, 124, 134, 24, 146, 158, 24, 168, 176, 24, 190)):
        r0, r1 = r + 2.2, r + wide - 2.2
        pale = wide < 30
        count = max(5, int(round(2 * np.pi * r1 / (235 if pale else rng.uniform(165, 205)))))
        a = np.linspace(0, 2 * np.pi, count, endpoint=False) + rng.uniform(0, 6) + rng.normal(0, .10, count) * 2 * np.pi / count
        for a0, a1 in zip(a, np.append(a[1:], a[0] + 2 * np.pi)):
            gap = 2.2 / r1
            arc = np.linspace(a0 + gap, a1 - gap, max(3, int((a1 - a0) * r1 / 62) + 2))
            line = lambda q, t: middle + q * np.column_stack([np.cos(t), np.sin(t)])
            shape = np.concatenate([line(r0, arc), line(r1, arc[::-1])])
            if shape[:, 0].max() < low or shape[:, 0].min() > high or np.abs(shape[:, 1]).min() > 1180 and (shape[:, 1] > 0).all() == (shape[:, 1] > 0).any():
                continue
            pieces = [clip(clip(clip(clip(shape, (-1, 0), -low), (1, 0), high), (0, 1), 1190), (0, -1), 1190)]
            # The shaft is open to the front, and the crevasse is not paved.
            for (x0, x1, y0, y1) in ((-999, 30, -212, 212), (-999, 424, 351, 481)):
                out = []
                for p in pieces:
                    if len(p) < 3 or p[:, 0].min() >= x1 or p[:, 1].max() <= y0 or p[:, 1].min() >= y1:
                        out.append(p)
                        continue
                    if p[:, 0].max() > x1:
                        out.append(clip(p, (-1, 0), -x1 - 2))
                        p = clip(p, (1, 0), x1)
                    out += [clip(p, (0, 1), y0), clip(p, (0, -1), -y1)] if len(p) > 2 else []
                pieces = out
            for p in pieces:
                if len(p) < 3 or area(p) < 420:
                    continue
                if not pale and rng.random() < .30:
                    i = int(rng.integers(len(p)))
                    way = (p[i] - p.mean(0)) / np.hypot(*(p[i] - p.mean(0)))
                    p = clip(p, way, way @ p[i] - rng.uniform(3, 8))
                slab(model, p, -abs(rng.normal(0, 1.5)) + (.6 if pale else 0), inlay if pale else slab_, rng, deep=22, bevel=4. if pale else 5.5, band=0.1 if pale else 6., split=1)
        r += wide


def footing(model, rng):
    """The cut below the floor: two courses of foundation, and nothing grows in them."""
    for z0, z1, f in ((-76, -29, -264), (-122, -80, -248)):
        y = -1190. - rng.uniform(0, 100)
        while y < 1190:
            w = rng.uniform(120, 230)
            parts = [(y, y + w)]
            for a, b in ((-164, 164), (352, 480)):
                parts = [q for p in parts for q in (((p[0], min(p[1], a)), (max(p[0], b), p[1])) if p[0] < b and p[1] > a else (p,)) if q[1] - q[0] > 22]
            for a, b in parts:
                mason.block(model, (f + 40 + rng.uniform(-5, 8), (a + b) / 2, (z0 + z1) / 2), (40, (b - a) / 2 - 2, (z1 - z0) / 2 - 1), ROCK, rng, wonky=(0, .02, .04), bevel=6, inset=5, grain=50, chips=int(rng.random() < .5), light=.95 if z0 > -100 else .8)
            y += w


def overhang(model, rng, spots=(-960, -742, -520, 560, 742, 980)):
    """What hangs into the picture from the cut above: steps that lead down and end in the air."""
    for y in spots:
        y, w = y + rng.uniform(-22, 22), rng.uniform(56, 88)
        for k in range(int(rng.integers(2, 4))):
            h = rng.uniform(20, 28)
            z = 640 - 13 - 27 * k
            mason.block(model, (-246 + 3 * k, y + rng.uniform(-6, 6), z), (30 - 4 * k, w * (1 - .30 * k), h / 2 + 1), ROCK, rng, bevel=4.5, inset=0, grain=0, chips=int(rng.random() < .6), light=.5, hide=((1, 0, 0), (0, 0, 1)))


class Hall(Model):
    """A hall whose stones keep to their own block.

    The inset in `mason._finish` can throw a point meters away from a sharp corner,
    and one such stone lay across the crevasse. The bevels are the outline of a
    stone, and mason gives them a second and lower roughness. What this file makes
    itself goes past this check, because the sides of a slab reach below its bevel.
    """
    def join(self, tris, quads, **fields):
        rough = np.asarray(fields.get('rough', 0.))
        if rough.ndim == 1 and len(np.unique(rough.round(3))) == 2:
            p = np.asarray(fields['point'])
            outline = p[rough < rough.max() - .04]
            if len(outline):
                fields['point'] = np.clip(p, outline.min(0) - 1, outline.max(0) + 1)
        super().join(tris, quads, **fields)


def base(layer, rng, holes, *, crown=None, rows=ROWS, **wall):
    """Floor, shaft, wall and ceiling of a hall in the Abyss."""
    hall = Hall(f'DeepHall{layer:02d}')
    shell.floor(hall, rng, SLAB, ROCK, face=False, x1=-400, soil=SOIL)
    shell.well(hall, rng, RIM, WALL)
    rings(hall, rng)
    footing(hall, rng)
    masonry(hall, rng, 536, holes, rows=rows, **wall)
    mortar(hall, 584, holes, pad=23.)
    cornice(hall, rng, skip=crown)
    # What the wall stands on. Without it one could look through the crevasse and under the back wall.
    for y in range(-1180, 1180, 236):
        mason.block(hall, (612, y + 118, -72), (40, 117, 66), DEEP, rng, bevel=5, inset=0, grain=0, chips=0, light=.5)
    overhang(hall, rng)
    return hall


# ── What lies beyond ───────────────────────────────────────────────────────

# The storeys repeat every 760. What is higher or lower than this would hang in the view of a neighbor.
PIT, VAULT = -262., 496.
HOT = Stuff(0xffb052, glow=4., rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)  # The flame in our lamps, far away.
NIGHT, STEEL, SILVER = 0x131d30, 0x46648e, 0xb4cdf0


def mist(model, *, x=2750., at=(350., 330.), wide=330., tall=420., beam=None, also=(), glow=1.2, base=.05, colors=(NIGHT, STEEL, SILVER), low=-300., high=VAULT, y0=-2500., y1=2700., seed=2, steps=5):
    """Pale air at the end of a dark place. It is brightest behind `at`, a point of the back wall, and light may fall into it from above."""
    # The points lie closer where the openings look, or the strokes would get teeth.
    y, z = np.meshgrid(np.interp(np.linspace(0, 1, 200), (0, .12, .88, 1), (y0, -1250, 1350, y1)), np.linspace(low, high, 72))
    ym, zm = sight(*at, x)
    t = base + np.exp(-(np.hypot((y - ym) / wide, (z - zm) / tall)) ** 1.7)
    for y_, z_, wide_, tall_, share in also:
        y_, z_ = sight(y_, z_, x)
        t = np.maximum(t, base + share * np.exp(-(np.hypot((y - y_) / wide_, (z - z_) / tall_)) ** 1.7))
    if beam is not None:
        by, half, share = beam
        by = sight(by, 0, x)[0]
        lean = by + (z - zm) * .10
        edge = np.clip((half * (1.25 - .25 * (z - low) / (high - low)) - np.abs(y - lean)) / (half * .5), 0, 1)
        t = t + share * edge * np.clip((z - low) / (high - low) + .25, 0, 1)
    n = noise.fbm(np.stack([y.ravel() * .0019, z.ravel() * .0034, 0 * z.ravel()], 1), 2, seed).reshape(y.shape)
    t = np.clip(t * (1 + .22 * n), 0, 1)
    q = t * steps + .25 * n
    t = .55 * t + .45 * (np.floor(q) + step(.15, .85, q % 1)) / steps  # Strokes, not an even gradient.
    t = np.clip(t, 0, 1)
    dye = np.array([linear(c) for c in colors])
    k = np.clip(t * 2, 0, 1.9999)
    i, w = k.astype(int), (k % 1)[..., None]
    props.sheet(model, np.stack([np.full_like(y, x), y, z], -1), dye=dye[i] * (1 - w) + dye[i + 1] * w, glow=glow, wear=0, rough=1)
    # The air lies on the ground too, and gets darker towards us. It starts far behind the wall: the hall below sees it from the side.
    xs, ys = np.meshgrid(np.linspace(1450, x, 16), np.linspace(y0, y1, 60))
    t = np.clip((xs - 900) / (x - 900), 0, 1) ** 1.5 * (.12 + .5 * np.exp(-((ys - ym) / (wide * 1.7)) ** 2))
    k = np.clip(t * 2, 0, 1.9999)
    i, w = k.astype(int), (k % 1)[..., None]
    props.sheet(model, np.stack([xs, ys, np.full_like(xs, PIT)], -1), dye=dye[i] * (1 - w) + dye[i + 1] * w, glow=glow, wear=0, rough=1)


def pale(color, glow, **how):
    """Stone in the distance: the air has taken its contrast."""
    return Stuff(color, vary=(3, .01, .02), line=.22, top=.22, glow=glow, mottle=.03, finish=Finish('Stone'), **how)


def giant(model, rng, f, stuff, *, eyes=0., head=True, seat=True, bow=0., light=1.):
    """One of the builders on their seats, a hundred units high. They sit as if somebody had told them to wait."""
    q = f.size
    how = dict(bevel=1.3 * q, inset=0, grain=0, light=light)
    piece = lambda m, h, **k: cut(model, f, m, h, stuff, rng, **{**how, **k})
    if seat:
        piece((20, 0, 19), (17, 27, 19), top=(1, .96))
        piece((36, 0, 46), (5, 27, 50), top=(1, .90))
        piece((2, 0, 1.6), (26, 32, 3.4))
    if not head:
        return
    for s in (-1, 1):
        piece((-6, s * 12.5, 21), (7.2, 7.4, 19), top=(1.12, 1.10))
        piece((-15, s * 13, 4), (9, 7.6, 3.6), top=(.8, .92))
        piece((5, s * 12.2, 44), (17.5, 8.6, 7), top=(1, .92))
        # Arms: they rest on the knees.
        piece((13, s * 27.5, 68), (6.6, 5.6, 13.5), top=(1.1, 1.12), shift=(1, -s * 1.5))
        piece((-1, s * 23.0, 55.5), (13.5, 5.2, 4.6), spin=(s * 14, 0, 0))
        piece((-14, s * 17.5, 54.5), (4.6, 6.2, 4.2), top=(.9, .9))
        piece((13.5, s * 24.5, 81), (9, 8.6, 6.6), top=(.8, .72))
    piece((-3, 0, 34), (6, 5.4, 14), top=(1, 1.1))
    piece((14, 0, 52), (10, 17, 6.6))
    piece((14.5, 0, 69), (9.6, 16.5, 12.5), top=(1.08, 1.30))
    g = f.then((12, 0, 86), pitch=bow)
    piece = lambda m, h, **k: cut(model, g, m, h, stuff, rng, **{**how, **k})
    piece((1, 0, 1), (7, 8, 5))
    piece((-1, 0, 12.5), (8.2, 8.0, 9.5), top=(1.06, 1.12))
    piece((-9.4, 0, 11), (2.2, 1.9, 4.8), top=(.6, .7), shift=(1, 0))
    piece((-8.8, 0, 17.6), (2.0, 7.4, 1.8))
    # A hood of flat stones behind it, and a crown of three steps.
    piece((4.5, 0, 9), (6.5, 14.8, 12.5), top=(1, .74))
    for z, w, h in ((23.6, 10.2, 2.6), (28.2, 7.8, 2.2), (32.0, 5.0, 1.9)):
        piece((-.5, 0, z), (w * .95, w, h), top=(.94, .94))
    if eyes:
        hot = Stuff(0x9cf6d2, glow=eyes, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
        for s in (-1, 1):
            cut(model, g, (-9.6, s * 3.9, 14.6), (.5, 1.5, .55), hot, rng, bevel=0, inset=0, grain=0)


def throne(model, rng, f, stuff, *, light=1.):
    """A seat for one of them, a hundred units high up to the crest: three steps, two arms, and a back with a door in it that leads nowhere."""
    q = f.size
    how = dict(bevel=1.2 * q, inset=0, grain=0, light=light)
    piece = lambda m, h, **k: cut(model, f, m, h, stuff, rng, **{**how, **k})
    for k, (w, d) in enumerate(((46, 34), (38, 27), (30.5, 20))):
        piece((6 - 2 * k, 0, 2.4 + 5 * k), (d, w, 2.4))
    piece((12, 0, 23.5), (13, 22, 8.4))
    piece((10, 0, 33.6), (16, 23.5, 1.9))
    for s in (-1, 1):
        piece((9, s * 25, 33), (16, 4.6, 18))
        piece((7, s * 25, 53), (19, 6, 2.6))
        piece((27, s * 21.5, 62), (4.6, 5.6, 30))
        piece((27, s * 15.5, 60), (3.4, 2.6, 26), light=light * .72)
        piece((26, s * 16, 95), (5.4, 6, 3.6))
    piece((31, 0, 60), (2, 13, 27), light=light * .45)
    piece((27, 0, 92), (5.4, 20.5, 4.4))
    for z, w in ((99.4, 15), (104.8, 9.5), (110, 5)):
        piece((27, 0, z), (4.6, w, 2.6))


def tiny_stair(model, rng, line, wide, stuff, *, rise=9., light=1.):
    """Steps for people, in a place that was not made for them. The line runs through (x, y, z)."""
    line = np.asarray(line, np.float64)
    for a, b in zip(line, line[1:]):
        n = max(2, int(abs(b[2] - a[2]) / rise))
        for k in range(n):
            p = a + (b - a) * (k + .5) / n
            way = np.degrees(np.arctan2(b[1] - a[1], b[0] - a[0]))
            long = np.hypot(b[0] - a[0], b[1] - a[1]) / n
            mason.block(model, p - (0, 0, rise), (long * .62, wide, rise), stuff, rng, spin=(way, 0, 0), bevel=1.6, inset=0, grain=0, chips=0, hide=((0, 0, -1),), light=light)


# ── Layer 19: the one that was watching ────────────────────────────────────

FACE = Paint(0x1e2430, 0x5e687e, 0x9aa6bb, jitter=0, edge=.40, wear=.3, finish=Finish('Stone'))
SPARK = Stuff(0x7df0c4, glow=1.5, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)


def calm(clay, p, paint, reach=11., sun=(-.45, -.35, .82)):
    """The color of a sculpted stone without a grain: light on its top, worn edges, and dirt in what is deep."""
    n = clay.normal(p, reach * .5)
    near, inner = clay.sample(p + reach * n) / reach, -clay.sample(p - reach * n) / reach
    t = .47 + .24 * (n @ unit(sun)) + paint.edge * step(.22, .75, 1 - inner) * step(.6, .95, near) - .46 * step(.12, .80, 1 - near)
    return ramp(paint.stops, t.astype(np.float32))


def visage(model, rng, at, size, *, yaw=0., pitch=0., fine=2.6, gaze=(5, -2)):
    """A face four hundred units high, built of the same courses as the walls. Local x is the depth, and the nose points to minus x."""
    f = Frame(at, yaw=yaw, pitch=pitch, size=size)
    c = Clay(np.asarray(at) - np.array([165, 190, 235]) * size, np.asarray(at) + np.array([40, 190, 235]) * size, fine)
    local = lambda p: ((p - f.at) @ f.turned) / size

    def put(shape, middle, reach, melt=5., gone=False):
        m, r = f(middle), np.linalg.norm(reach) * size
        (c.cut if gone else c.add)(lambda p: (shape(local(p)) * size).astype(np.float32), m - r, m + r, 0, melt * size)

    def ball(middle, half, melt=5., gone=False):
        middle, half = np.array(middle, np.float32), np.array(half, np.float32)

        def shape(q):
            k = np.linalg.norm((q - middle) / half, axis=-1)
            return (k - 1) * half.min() * np.clip(k, .5, 1)
        put(shape, middle, half, melt, gone)

    def bar(points, radii, melt=5., gone=False, flat=1.):
        for a, b, ra, rb in zip(points, points[1:], radii, radii[1:]):
            a, b = np.array(a, np.float32), np.array(b, np.float32)
            k = np.array([1, 1, 1 / flat], np.float32)
            put(lambda q, a=a, b=b, ra=ra, rb=rb: capsule(q * k, a * k, b * k, ra, rb), (a + b) / 2, np.abs(b - a) / 2 + max(ra, rb) * max(1, flat), melt, gone)

    def stone(middle, half, r, turn=(0, 0, 0), melt=5., gone=False):
        middle = np.array(middle, np.float32)
        put(lambda q: box(spin(q - middle, *turn), half, r), middle, half, melt, gone)
    # The head: a block with soft corners that narrows to the chin.
    side = np.array([0, .955, -.297], np.float32)

    def head(q):
        d = box(q - np.array([0, 0, 10], np.float32), (92, 142, 214), 52)
        p = np.stack([q[..., 0], np.abs(q[..., 1]), q[..., 2]], -1)
        d = np.maximum(d, p @ side - 150)
        return np.maximum(d, -q[..., 0] * .94 + p[..., 1] * .34 - 104)
    put(head, (0, 0, 10), (92, 142, 214), 0)
    for s in (-1, 1):
        bar([(-103, s * 10, 60), (-108, s * 34, 71), (-105, s * 66, 80), (-94, s * 94, 78), (-76, s * 118, 66)], (13, 15, 15, 13, 9), 7)   # Brow, in one calm line,
        ball((-80, s * 82, -34), (32, 40, 36), 18)                                           # cheeks,
        ball((-104, s * 58, 25), (44, 43, 27), 6, True)                                      # and the holes that it looks out of.
        ball((-66, s * 57, 23), (30, 36, 24), 2)                                             # The eye itself is a ball of dark stone
        w = np.linspace(0, np.pi, 8)                                                          # under a heavy lid.
        lid = lambda up, out: [(-87 - out * np.sin(q) + 5 * q / np.pi, s * (19 + 78 * q / np.pi), 13 + 5 * q / np.pi + up * np.sin(q) ** .8) for q in w]
        bar(lid(24, 14), 4 + 4.5 * np.sin(w), 2)
        bar(lid(-12, 9), 3.6 + 2.2 * np.sin(w), 3)
        ball((-102, s * 25, -47), (22, 17, 16), 6)                                           # Wings of the nose, and the fold beside them.
        bar([(-104, s * 42, -46), (-94, s * 70, -78), (-84, s * 84, -108)], (3, 4.5, 3), 9, True)
        ball((12, s * 150, -4), (26, 14, 62), 6)                                             # Long ears.
        ball((-4, s * 160, 8), (22, 9, 36), 3, True)
        ball((6, s * 150, -84), (19, 13, 30), 10)
    # A nose with a flat back and two flat sides, like everything that was cut here.
    def nose(q):
        k = np.clip((62 - q[..., 2]) / 104, 0, 1.1)
        front, wide = -(108 + 40 * k), 9 + 9 * k
        y = np.abs(q[..., 1])
        d = np.maximum(front - q[..., 0], (y - wide) * .9 - (q[..., 0] - front) * .42)
        return np.maximum(np.maximum(d * .93, np.abs(q[..., 2] - 4) - 66), q[..., 0] + 70)
    put(nose, (-110, 0, 4), (44, 44, 68), 6)
    ball((-128, 0, -44), (24, 21, 17), 7)
    stone((-150, 0, -77), (54, 60, 14), 2, melt=4, gone=True)
    # Full lips, shut. The corners go up: it knows us.
    bar([(-84, -66, -101), (-103, -30, -99), (-110, -9, -94), (-108, 0, -97), (-110, 9, -94), (-103, 30, -99), (-84, 66, -101)], (5, 10, 11, 10, 11, 10, 5), 4)
    bar([(-84, -58, -108), (-105, -24, -122), (-109, 0, -124), (-105, 24, -122), (-84, 58, -108)], (5, 12, 14, 12, 5), 4)
    bar([(-90, -78, -96), (-107, -40, -109), (-116, 0, -109.5), (-107, 40, -109), (-90, 78, -96)], (3.4, 3, 3, 3, 3.4), 2, True)
    # Its eyes were drilled, and something is awake at the end of the holes.
    pupil = lambda s: np.array([-68 - 30 * np.sqrt(1 - (gaze[0] / 36) ** 2 - ((gaze[1] - 2) / 24) ** 2), s * 57 + gaze[0], 21 + gaze[1]])
    for s in (-1, 1):
        bar([pupil(s) - (9, 0, 0), pupil(s) + (9, 0, 0)], (6.6, 6.6), 1.5, True)
    bar([(-104, -26, -147), (-108, 0, -149), (-104, 26, -147)], (6, 8, 6), 9, True)
    ball((-84, 0, -178), (32, 46, 28), 14)
    # A band across the forehead, and the first step of the crown.
    stone((-20, 0, 142), (92, 150, 14), 5, melt=3)
    stone((-14, 0, 192), (90, 156, 32), 6, melt=2)
    # The courses run straight through it. It was built, and nobody has seen anybody build it.
    joints, upright = (-134, -62, 52, 124, 160), ((-90, 6, 100), (-46, 62))
    near = np.abs(c.d) < 12
    q = local(c.points()[near])
    row = np.digitize(q[:, 2], joints)
    gap = np.min([np.abs(q[:, 2] - j) for j in joints], 0)
    for r in range(len(joints) + 1):
        inside = row == r
        for y in upright[r % 2] if r != 2 else (-112, 0, 112):
            gap[inside] = np.minimum(gap[inside], np.abs(q[inside, 1] - y))
    # One old crack, from the brow over the cheek to the jaw.
    line = np.array([(74, 128), (98, 84), (110, 40), (100, 2), (84, -40), (106, -84), (92, -138)])
    crack = np.full(len(q), 99., np.float32)
    for a, b in zip(line, line[1:]):
        t = np.clip(((q[:, 1:] - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        crack = np.minimum(crack, np.linalg.norm(q[:, 1:] - a - t[:, None] * (b - a), axis=1))
    crack = np.where(q[:, 0] < -20, crack, 99)
    # Joints stop at the eyes, the nose and the mouth: the masons cut those out of whole stones.
    whole = np.zeros(len(q), bool)
    for m, h in (((0, -20), (34, 76)), ((-58, 24), (44, 30)), ((58, 24), (44, 30)), ((0, -110), (70, 23))):
        whole |= np.linalg.norm((q[:, 1:] - m) / h, axis=1) < 1
    gap[whole] = 99
    c.d[near] += (4.2 * np.clip(1.3 - gap / 2.2, 0, 1) + 8 * np.clip(1.2 - crack / 3.8, 0, 1)) * size

    def shade(p, n, dye, part, edge, cavity):
        q = local(p)
        row = np.digitize(q[:, 2], joints)
        cell = np.zeros(len(q), np.int64)
        for r in range(len(joints) + 1):
            inside = row == r
            cell[inside] = np.digitize(q[inside, 1], upright[r % 2] if r != 2 else (-112, 0, 112)) + 5 * r
        tone = 1 + .20 * (noise._hash(cell, cell * 0, cell * 0, 7).astype(np.float32) / 4294967296. - .5)
        dye = calm(c, p, FACE) * tone[:, None]
        for s in (-1, 1):
            d = np.linalg.norm((q - (-66, s * 57, 23)) / (30, 36, 24), axis=1)
            dye = mix(dye, np.broadcast_to(linear(0x0d1119), dye.shape), np.clip((1.10 - d) * 9, 0, 1) * (np.abs(q[:, 2] - 21) < 15))
        return dye
    p = model.clay(c, {0: FACE}, shade=shade, keep=lambda p: p[:, 0] < at[0] + 12)
    model.parts['normal'][-1] = mix(model.parts['normal'][-1], c.normal(p, 3.4 * c.voxel), .72).astype(np.float32)
    for s in (-1, 1):
        spun(model, f(pupil(s) + (9, 0, 0)), f.way((-1, 0, 0)), [(6.4 * size, 0, 0), (4.8 * size, 1.6, .4), (0, 2.4, 0)], SPARK, rng, sides=14)
    # The mark of the place on the forehead.
    g = f.then((-116, 0, 143))
    seal(model, rng, g.at, 15 * size, rings=2, turn=45, stuff=TRIM)
    return f


def fallen(model, rng, spots, *, stuffs=(WALL, DEEP)):
    """Blocks that lie where they came down: (x, y, z, half width, turn)."""
    for x, y, z, w, turned in spots:
        mason.block(model, (x, y, z), (w * rng.uniform(.6, .75), w, w * rng.uniform(.55, .7)), stuffs[int(rng.integers(2))], rng, spin=(turned, rng.uniform(-9, 9), rng.uniform(-14, 14)), wonky=(.03, .03, .03), bevel=min(7, w * .16), inset=min(6, w * .12),
                    grain=0, chips=2, hide=((0, 0, -1),))


def columns(model, rng, spots, stuff, *, low=PIT, high=VAULT):
    """Pillars that go up into the dark and down into the dark: (x, y, half width)."""
    for x, y, w in spots:
        z = low
        while z < high:
            h = min(w * rng.uniform(2.2, 3.4), high - z)
            mason.block(model, (x, y, z + h / 2), (w * .6, w * rng.uniform(.95, 1.05), h / 2 - w * .02), stuff, rng, bevel=w * .10, inset=0, grain=0, chips=0, hide=((1, 0, 0),))
            z += h


def waiting(rng):
    """A stair goes up to a terrace. Two of them sit there as if somebody had told them to wait, and the seat between them is empty."""
    made = Model('DeepFar19')
    near, middle, away = pale(0x1c2536, .0), pale(0x3d5272, .16), pale(0x7f9cc4, .52)
    mist(made, at=(350, 455), wide=230, tall=330, beam=(352, 70, .45), glow=1.1, base=.16)
    for y in range(-1500, 1500, 236):
        mason.block(made, (642, y + rng.uniform(-9, 9), -14), (48, 116, 13), SLAB, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), bevel=5, inset=6)
    # The stair was cut for people. It starts at our door.
    stone = pale(0x56709a, .30)
    line = [(700, 362, -24), (1260, 408, 34), (2060, 482, 150)]
    tiny_stair(made, rng, line, 74, stone, rise=7)
    for a, b in zip(line, line[1:]):
        for s in (-1, 1):
            a_, b_ = np.array(a) + (0, s * 88, 6), np.array(b) + (0, s * 88, 6)
            n = 4
            for k in range(n):
                p, q = a_ + (b_ - a_) * k / n, a_ + (b_ - a_) * (k + .96) / n
                mason.hew(made, [(e[0], e[1] + w, e[2] + h) for e in (p, q) for w in (-13, 13) for h in (-60, 13)], middle, rng, bevel=3, inset=0, grain=0, chips=0, wonky=(0, 0, 0))
    # The terrace, and who sits on it.
    y0 = sight(350, 0, 2280)[0]
    for k, (x, z, h) in enumerate(((2080, 118, 34), (2150, 152, 34))):
        for i in range(-4, 5):
            mason.block(made, (x + 240, y0 + i * 128, z - h / 2), (240, 62, h / 2 - 1), stone if k else middle, rng, bevel=4, inset=0, grain=0, chips=0)
    mason.block(made, (2330, y0, -80), (230, 560, 180), near, rng, bevel=0, inset=0, grain=0, chips=0)
    throne(made, rng, Frame((2400, y0, 150), size=2.30), away)
    for s in (-1, 1):
        giant(made, rng, Frame((2250, y0 + s * 142, 150), yaw=-s * 30, size=1.62), middle, bow=8)
    columns(made, rng, [(1500, sight(350 + s * 196, 0, 1500)[0], 62) for s in (-1, 1)], near)
    columns(made, rng, [(2640, sight(350 + s * d, 0, 2640)[0], 46) for s in (-1, 1) for d in (112, 260)], middle)
    columns(made, rng, [(1500, y, 80) for y in (-1500, -1180, 1420, 1720)], near)
    columns(made, rng, [(2300, y, 80) for y in (-2050, -1640, -1250, 1500, 1840, 2200)], middle)
    # One of our lamps stands halfway up. Somebody has been here before.
    lamp = Stuff(0xffb052, glow=5., rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
    mason.block(made, (1010, 446, 32), (2.2, 2.2, 26), near.finished(Finish('Iron')), rng, bevel=0, inset=0, grain=0, chips=0)
    mason.block(made, (1010, 446, 64), (6, 6, 8), lamp, rng, bevel=2, inset=0, grain=0, chips=0)
    return made


def layer19(rng):
    # Something has taken the wall apart from behind, course by course.
    torn = stair([(96, 206, -474, -230), (206, 282, -510, -190), (282, 344, -526, -176), (344, 452, -518, -170), (452, 640, -534, -160)])
    door = gate(DOOR, 126, 282, lean=10)
    crown = stair([(344, 452, DOOR - 150, DOOR + 150), (452, 540, DOOR - 100, DOOR + 100)])
    side = [gate(-900, 84, 282, lean=8), gate(1010, 84, 282, lean=8)]
    hall = base(19, rng, [torn, door, crown, *side])
    visage(hall, rng, (692, -352, 345), 1.30, yaw=-9, pitch=5)
    fallen(hall, rng, ((452, -452, 26, 46, 18), (430, -268, 20, 36, -28), (486, -360, 22, 40, 8), (404, -340, 11, 19, 40), (470, -180, 15, 27, -12), (415, -520, 14, 24, 60)))
    # The gate: a door, our names on the stone above it, and over that a window that closes step by step.
    doorway(hall, rng, DOOR, 126, 282, x=514, lean=10, band=62, head=62, over=16, cap=False)
    nested(hall, rng, DOOR, 126, 282, 3, x=514, step=44, shrink=.84, first=1)
    mason.block(hall, (560, DOOR, 346), (44, 158, 5), DEEP, rng, bevel=2.5, inset=0, grain=0, chips=1, light=.55)
    corbels(hall, rng, DOOR, ((348, 404, 150), (404, 452, 122), (452, 498, 92), (498, 540, 58)), 206)
    for y in (-900, 1010):
        doorway(hall, rng, y, 84, 282, lean=8, band=44)
    for y in (-650, -112, 622, 830, -1110):
        pier(hall, rng, y)
    return hall, waiting(rng)


# ── Layer 20: both charts are accurate, and they do not match ──────────────

def traveller(model, rng, at, high, *, flip=False, light=1.):
    """Somebody in a cloak, far away, with one of our lamps."""
    made = Model('traveller')
    q = high / 100
    dark = Textile(0x24324a, 0x2a3850, fabric=Fabric('MilledWool'), vary=(0, 0, 0), line=.7, top=.5, glow=.35)
    hot = Stuff(0xffb052, glow=4.5, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
    mason.lathe(made, (0, 0, 0), [(25 * q, 0, 0), (21 * q, 26 * q, 0), (17 * q, 58 * q, 0), (20 * q, 68 * q, .4), (13 * q, 78 * q, 0), (13.5 * q, 88 * q, 0), (9 * q, 97 * q, 0), (0, 101 * q, 0)], dark, rng, sides=12, flutes=6, deep=2 * q)
    tube(made, [(0, 15 * q, 66 * q), (-6 * q, 30 * q, 60 * q)], 4 * q, dark, rng)
    mason.block(made, (-7 * q, 32 * q, 49 * q), (5 * q, 5 * q, 7 * q), hot, rng, bevel=1.4 * q, inset=0, grain=0, chips=0)
    x, y, z = at
    if flip:
        flipped(model, made, y, z, x)
    else:
        model.merge(made, lambda p, n: (p + np.array(at, np.float32), n))


def twice(rng):
    """One stair, and the same stair. They end at the same light."""
    made = Model('DeepFar20')
    near, middle, stone = pale(0x1c2536, .0), pale(0x3d5272, .16), pale(0x56709a, .30)
    mist(made, at=(350, 313), wide=250, tall=300, also=((-335, 330, 380, 420, .82),), glow=1.1, base=.14)
    for y in range(-1500, 1500, 236):
        mason.block(made, (642, y + rng.uniform(-9, 9), -14), (48, 116, 13), SLAB, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), bevel=5, inset=6)
    for turned in (False, True):
        half = Model('half') if turned else made
        line = np.array([(700, 362, -24), (1300, 411, 16), (2060, 482, 62)] if not turned else [(690, -348, -586), (1300, -375, -412), (2060, -400, -196)], float)
        tiny_stair(half, rng, line, 78, stone, rise=17 if turned else 7)
        for a, b in zip(line, line[1:]):
            for s in (-1, 1):
                p, q = a + (0, s * 92, 6), b + (0, s * 92, 6)
                for k in range(4):
                    e = [p + (q - p) * (k + w) / 4 for w in (0, .96)]
                    mason.hew(half, [(v[0], v[1] + w, v[2] + h) for v in e for w in (-13, 13) for h in (-60, 13)], middle, rng, bevel=3, inset=0, grain=0, chips=0, wonky=(0, 0, 0))
        if turned:
            flipped(made, half)
    traveller(made, rng, (1040, 404, 4), 118)
    traveller(made, rng, (1040, 340, 486), 118, flip=True)
    columns(made, rng, [(1700, sight(-335 + s * 176, 0, 1700)[0], 66) for s in (-1, 1)] + [(2300, sight(-335 + s * 84, 0, 2300)[0], 44) for s in (-1, 1)], middle)
    columns(made, rng, [(1500, y, 80) for y in (-1500, -1180, 1420, 1720)], near)
    return made


def layer20(rng):
    # The left one stands on its head: narrow where we stand, and wide where its floor is.
    middle = -338
    fall = stair([(124, 206, middle - 112, middle + 112), (206, 282, middle - 150, middle + 150), (282, 344, middle - 178, middle + 178), (344, 640, middle - 190, middle + 190)])
    door = gate(DOOR, 126, 282, lean=10)
    twin = Opening(lambda z, pad: (DOOR - 116 - 10 * np.clip((z - 344) / 282, 0, 1) - pad, DOOR + 116 + 10 * np.clip((z - 344) / 282, 0, 1) + pad), 344, 640)
    side = [gate(-900, 84, 282, lean=8), gate(1010, 84, 282, lean=8)]
    hall = base(20, rng, [fall, door, twin, *side], rows=(0, 58, 124, 206, 282, 344, 452, 540), crown=lambda y, k: abs(y - middle) < 215 or abs(y - DOOR) < 205)
    corbels(hall, rng, middle, ((128, 206, 66, 130), (206, 282, 112, 168), (282, 344, 154, 196), (344, 452, 180, 208), (452, 546, 180, 208), (546, 640, 180, 208)), 0)
    mason.block(hall, (538, middle, 112), (46, 146, 15), TRIM, rng, wonky=(0, .005, .01), bevel=6, inset=5, chips=1)
    # Two doors share the stone with our names on it. For one of them we are the ones on the ceiling.
    doorway(hall, rng, DOOR, 126, 282, x=514, lean=10, band=62, head=62, over=16, cap=False)
    nested(hall, rng, DOOR, 126, 282, 2, x=514, step=52, shrink=.84, first=1)
    other = Model('twin')
    doorway(other, rng, 0, 126, 282, x=514, lean=10, band=62, head=0, cap=False)
    nested(other, rng, 0, 126, 282, 2, x=514, step=52, shrink=.84, first=1)
    flipped(hall, other, DOOR, 626)
    for y in (-900, 1010):
        doorway(hall, rng, y, 84, 282, lean=8, band=44)
    for y, turned in ((-650, False), (-104, True), (622, True), (830, False), (-1110, True)):
        if turned:
            other = Model('pier')
            pier(other, rng, 0)
            flipped(hall, other, y, 540)
        else:
            pier(hall, rng, y)
    camp(hall, rng, middle, 532)
    return hall, twice(rng)


CLOAK = (
    Paint(0x141d30, 0x2f4a66, 0x7296b4, finish=OUTFIT[0], jitter=0, edge=.35),
    Paint(0x1f1a1e, 0x4a3d40, 0x8a7468, finish=OUTFIT[1], jitter=0, edge=.45),
    Paint(0x1e222c, 0x4d5566, 0xa8b4c8, finish=OUTFIT[2], jitter=0, edge=.6),
    Paint(0x3a2822, 0x8a6654, 0xc09a82, finish=OUTFIT[3], jitter=0, edge=.3),
    Paint(0xffc070, 0xffc070, 0xffe0b0, finish=OUTFIT[4], glow=3., jitter=0, edge=0),
)


def camp(hall, rng, middle, z):
    """Our outpost, with a light in its windows. It stands on the ceiling, and so does somebody who wears our cloak."""
    yard = works.YARDS['abyss']
    made = Model('camp')
    for y0, y1 in ((-196, -84), (-84, 20), (20, 116), (116, 200)):
        for x0, x1 in ((-172, -60), (-60, 120)):
            mason.block(made, ((x0 + x1) / 2, (y0 + y1) / 2, -21), ((x1 - x0) / 2 - 1.5, (y1 - y0) / 2 - 1.5, 21 + rng.uniform(-1, 1)), RIM, rng, bevel=5, inset=5, chips=1)
    house = Model('house')
    works.outpost(house, yard, rng)
    made.merge(house, lambda p, n: (p * .92 + np.array([0, 52, 0], np.float32), n))
    works.crate(made, (-108, 156, 0), 20, yard, rng, yaw=12)
    works.crate(made, (-104, 159, 38), 13, yard, rng, yaw=-9)
    works.barrel(made, (-60, -128, 0), 17, yard, rng)
    f = Frame((-132, -76, 0), yaw=-10, size=.84)
    c = Clay(f.at - (62, 62, 8), f.at + (62, 62, 172), 2.2)
    s = Sculpt(c, f)
    comrade(s, 'Scout', look=12, dressed=True)
    made.clay(c, dict(enumerate(CLOAK)), finishes=EQUIPMENT, paint_ids=EQUIPMENT_DYES)
    for y in (-1, 1):
        spun(made, f((-14.6, y * 5.2 + 3, 157)), f.way((-1, 0, 0)), [(2.4, -2, 0), (1.8, .8, 0), (0, 1.2, 0)], SPARK, rng, sides=8)
    flipped(hall, made, middle, z, 806)


# ── Layer 21: the echo comes before the voice ─────────────────────────────

STATUE = (
    Paint(0x20273a, 0x626d84, 0xa4b0c6, finish=Finish('Stone'), jitter=0, edge=.42, wear=.3),
    Paint(0x1c2230, 0x4d566a, 0x8a95aa, finish=Finish('Stone'), jitter=0, edge=.42, wear=.3),
    Paint(0x262e40, 0x7a869c, 0xbecadc, finish=Finish('Stone'), jitter=0, edge=.46, wear=.3),
    Paint(0x242b3c, 0x727e94, 0xb2bed2, finish=Finish('Stone'), jitter=0, edge=.38, wear=.3),
    Paint(0x2c5a50, 0x63d9ad, 0xb0f4da, finish=Finish('Stone'), polished=.6, glow=.55, jitter=0, edge=.2, wear=.3),
)


def cast(model, f, kind, paints, *, look=0., fine=2.7, crack=(), reach=78, joints=(), dressed=False, **how):
    """One of us, in stone or in cloth."""
    q = f.size
    c = Clay(f.at - np.array([reach, reach, 8]) * q, f.at + np.array([reach, reach, 208]) * q, fine)
    s = Sculpt(c, f)
    comrade(s, kind, look, dressed=dressed)
    if dressed:
        how.update(finishes=EQUIPMENT, paint_ids=EQUIPMENT_DYES)
    for points, wide in crack:
        s.bar(points, wide, gone=True, melt=.5)
    if len(joints):
        # They were built of courses, like everything here.
        near = np.abs(c.d) < 9
        z = s.local(c.points()[near])
        gap = np.min([np.abs(z[:, 2] - j + .05 * z[:, 1]) for j in joints], 0)
        c.d[near] += 3. * np.clip(1.4 - gap / 1.3, 0, 1)

    def shade(p, n, dye, part, edge, cavity):
        for k in np.unique(part // 1000):
            at = part // 1000 == k
            dye[at] = calm(c, p[at], paints[k], reach=9.)
        return dye
    return model.clay(c, dict(enumerate(paints)), shade=shade, **how)


def ahead(rng):
    """A row of doors that stand in no wall, and five people who go through them. They have our gear, and they are ahead of us."""
    made = Model('DeepFar21')
    near, middle, stone = pale(0x1c2536, .0), pale(0x35486a, .18), pale(0x5f7aa2, .34)
    mist(made, at=(350, 205), wide=330, tall=520, also=((-332, 330, 420, 460, .74),), glow=1.12, base=.16, colors=(0x162136, 0x4d6c94, 0xc0d6f2), steps=6)
    for y in range(-1500, 1500, 236):
        mason.block(made, (642, y + rng.uniform(-9, 9), -14), (48, 116, 13), SLAB, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), bevel=5, inset=6)
    # Everything here is laid out as we see it: how high it seems on the back wall, and how large.
    foot = lambda x: float(np.interp(x, (700, 900, 1250, 1700, 2300, 2700), (12, 48, 90, 118, 140, 150)))
    spot = lambda x, y=0.: np.array([x, *sight(DOOR + y, foot(x), x)])
    xs = np.linspace(700, 2600, 15)
    for a, b in zip(xs, xs[1:]):
        wide = [np.interp(v, (700, 2600), (96, 20)) * (v + 2603) / 3163 for v in (a, b)]
        p, q = spot(a), spot(b)
        mason.hew(made, [(v[0] + (4 if v is p else -4), v[1] + side * w, v[2] + h) for v, w in ((p, wide[0]), (q, wide[1])) for side in (-1, 1) for h in (-34, 0)], stone if len(made.parts['point']) % 2 else middle, rng, bevel=3, inset=0, grain=0, chips=0, wonky=(0, 0, 0))
    for k, (x, size, stuff) in enumerate(((930, .72, near), (1330, .52, middle), (1800, .37, middle), (2350, .26, stone))):
        q = size * (x + 2603) / 3163
        other = Model('door')
        doorway(other, rng, 0, 90, 282, x=0, lean=10, band=46, head=62, over=16, cap=False, stuff=stuff, grain=0)
        at = spot(x)
        made.merge(other, lambda p, n: ((p * q + at).astype(np.float32), n))
    # One atmospheric dye and light per traveller, including the gear.
    for k, (x, y, high) in enumerate(((800, -34, 104), (1010, 30, 88), (1180, -22, 74), (1480, 14, 58), (1640, -14, 52))):
        q = high * (x + 2603) / 3163 / 180
        c = (0x1a2438, 0x1e2a42, 0x24334e, 0x2f4262, 0x384e72)[k]
        shades = tuple(Paint(c, c, c, finish=finish, glow=.55, jitter=0, edge=0, wear=0) for finish in OUTFIT)
        cast(made, Frame(spot(x, y), yaw=180 if k != 3 else 14, size=q), GEAR[k], shades, fine=max(3.2, 7 * q), dressed=True)
    columns(made, rng, [(2560, sight(DOOR + s * d, 0, 2560)[0], 56) for s, d in ((-1, 200), (1, 200))], middle)
    columns(made, rng, [(2450, sight(-332 + s * 118, 0, 2450)[0], 60) for s in (-1, 1)], middle)
    columns(made, rng, [(1500, y, 80) for y in (-1500, -1180, 1460, 1760)], near)
    return made


def layer21(rng):
    left = -334
    hall_ = stair([(96, 452, left - 184, left + 184), (452, 640, left - 146, left + 146)])
    open_ = stair([(-40, 344, 146, 592), (344, 452, 146, 592), (452, 540, 190, 548), (540, 640, 236, 504)])
    side = [gate(-900, 84, 282, lean=8), gate(1070, 84, 282, lean=8)]
    hall = base(21, rng, [hall_, open_, *side], crown=lambda y, k: abs(y - 369) < 170)
    corbels(hall, rng, left, ((99, 206, 176), (206, 344, 176), (344, 452, 176), (452, 546, 138)), 204)
    corbels(hall, rng, 369, ((452, 546, 172, 196), (546, 640, 128, 196)), 0)
    # They stand where we never stood, in the order in which we walk.
    for x0, x1, z in ((600, 700, 100), (700, 860, 226)):
        for k in range(4):
            y = left - 190 + 95 * k
            mason.block(hall, ((x0 + x1) / 2, y + 47.5, z - 34), ((x1 - x0) / 2 - 1, 46.5, 34), DEEP if z < 200 else WALL, rng, bevel=5, inset=5, chips=int(rng.random() < .5))
    nick = [([(-34, 45, 60), (-26, 41, 63)], 2.6)]
    for kind, x, y, z, size, yaw, look in (('Scout', 772, -442, 226, 1.24, 10, 0), ('Vanguard', 762, -332, 226, 1.30, 2, 4), ('Arcanist', 772, -224, 226, 1.24, -8, -6), ('Medic', 652, -390, 100, 1.12, 6, 30), ('Saboteur', 652, -276, 100, 1.12, -6, 0)):
        cast(hall, Frame((x, y, z), yaw=yaw, size=size), kind, STATUE, look=look, crack=nick if kind == 'Vanguard' else (), joints=(24, 73, 121, 146) if z > 200 else (50, 98, 143))
    # A door without a wall.
    doorway(hall, rng, DOOR, 90, 282, x=492, lean=10, band=48, deep=74, head=62, over=22, cap=False)
    mason.block(hall, (530, DOOR, 3), (52, 150, 5), TRIM, rng, bevel=3, inset=0, chips=1, hide=((0, 0, -1),))
    fallen(hall, rng, ((520, 572, 14, 26, 20), (478, 548, 9, 15, -30)))
    for y in (-900, 1070):
        doorway(hall, rng, y, 84, 282, lean=8, band=44)
    for y in (-650, -100, 654, 870, -1110):
        pier(hall, rng, y)
    return hall, ahead(rng)


# ── Layer 22: stacked for the way home ────────────────────────────────────

CRATE = Stuff(0x2b3040, 0x35323c, vary=(5, .03, .04), line=.42, top=.30, finish=Finish('Wood'))
SLAT = Stuff(0x4a5164, 0x55505a, vary=(5, .02, .04), line=.42, top=.34, finish=Finish('Wood'))
CHALK = Stuff(0xd8e4f4, rough=1, vary=(0, 0, .03), line=0, top=0, mottle=.06, warm=0, glow=.10)


def arrow(model, f, r, rng, stuff=CHALK):
    """A chalk arrow that points up: the way home. The frame's front is what it is drawn on."""
    for a, b in (((0, -r), (0, r * .78)), ((-r * .62, r * .22), (0, r * .92)), ((r * .62, r * .22), (0, r * .92))):
        a, b = np.array(a, float), np.array(b, float)
        way = unit(b - a)
        side = np.array([-way[1], way[0]]) * r * .13
        q = [a - way * r * .1 - side, b + way * r * .1 - side, b + way * r * .1 + side, a - way * r * .1 + side]
        p = f(np.array([(-.8, *v) for v in q]))
        emit(model, p, np.tile(f.way((-1, 0, 0)), (4, 1)), [(0, 1, 2, 3)], stuff, rng)


def supply(model, rng, f, half, *, mark=True, tone=CRATE, seal_=None):
    """A crate of ours, black with age: a box, a frame around its front, and an arrow."""
    d, w, h = half
    post, rail, runner = (SLAT.along(f.way(axis)) for axis in ((0, 0, 1), (0, 1, 0), (1, 0, 0)))
    cut(model, f, (0, 0, 0), (d, w - 1, h - 1), tone, rng, bevel=2.4, inset=0, grain=0)
    e = min(w, h) * .17
    for s in (-1, 1):
        cut(model, f, (-d - 1.5, s * (w - e), 0), (3.4, e, h), post, rng, bevel=1.8, inset=0, grain=0)
        cut(model, f, (-d - 1.5, 0, s * (h - e)), (3., w - 2 * e - .6, e), rail, rng, bevel=1.8, inset=0, grain=0)
        cut(model, f, (0, s * (w * .62), h), (d + 1, e * .8, 2.4), runner, rng, bevel=1.4, inset=0, grain=0)
    if mark:
        arrow(model, f.then((-d - .4, 0, 0)), min(w, h) * .50, rng)


def homeward(rng):
    """One stair as wide as a street. It leads up and home, and everything stands ready beside it."""
    made = Model('DeepFar22')
    near, middle, stone = pale(0x1a2234, .0), pale(0x33456a, .18), pale(0x6583b0, .36)
    mist(made, at=(350, 470), wide=250, tall=360, also=((-335, 420, 300, 420, .80),), glow=1.15, base=.12, colors=(0x121b2e, 0x456494, 0xcfe0f6), steps=5)
    for y in range(-1500, 1500, 236):
        mason.block(made, (642, y + rng.uniform(-9, 9), -14), (48, 116, 13), SLAB, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), bevel=5, inset=6)
    post = near.finished(Finish('Iron'))
    crate = near.finished(Finish('Wood'))
    line = np.array([(700, 362, -20), (2420, 512, 292)], float)
    tiny_stair(made, rng, line, 104, stone, rise=12)
    a, b = line
    for s in (-1, 1):
        for k in range(9):
            t = (k + .5) / 9
            p = a + (b - a) * t
            mason.block(made, p + (0, s * 136, -14), ((b - a)[0] / 18 - 3, 30, 40), middle, rng, spin=(5, 0, 0), bevel=4, inset=0, grain=0, chips=0)
            # Somebody has put lamps on both sides, and black crates between them.
            q = 1 + .5 * t
            cut(made, Frame(p + (-40, s * 122, 27)), (0, 0, 9 * q), (3 * q, 3 * q, 10 * q), post, rng, bevel=0, inset=0, grain=0)
            cut(made, Frame(p + (-40, s * 122, 27)), (0, 0, 24 * q), (5.2 * q, 5.2 * q, 6.4 * q), HOT, rng, bevel=1.4 * q, inset=0, grain=0)
            if k > 1:
                e = 25 * q
                for j in range(1 + (k + (s > 0)) % 2):
                    f = Frame(p + (30, s * (156 + 3 * j), 27 + e + 2 * e * j), yaw=s * 4)
                    cut(made, f, (0, 0, 0), (e * .9, e, e * .97), crate, rng, bevel=2.4, inset=0, grain=0)
    # A gate stands at the end. Behind it is the only thing that is really bright.
    top, y = b[2], b[1]
    for s in (-1, 1):
        for z0, z1, w0, w1 in ((-40, 92, 78, 150), (92, 126, 58, 160), (126, 156, 34, 170)):
            mason.block(made, (2460, y + s * (w0 + w1) / 2, top + (z0 + z1) / 2), (44, (w1 - w0) / 2 - 1, (z1 - z0) / 2 - 1), middle, rng, bevel=4, inset=0, grain=0, chips=0)
    mason.block(made, (2460, y, top + 172), (50, 182, 15), middle, rng, bevel=4, inset=0, grain=0, chips=0)
    columns(made, rng, [(x, a[1] + (b - a)[1] * (x - 700) / 1900 + s * 330, 58) for x in (1250, 1750, 2250) for s in (-1, 1)], middle)
    columns(made, rng, [(2300, sight(-335 + s * 150, 0, 2300)[0], 66) for s in (-1, 1)], middle)
    columns(made, rng, [(1500, y, 80) for y in (-1500, -1180, 1420, 1720)], near)
    return made


def layer22(rng):
    left = -336
    # The left opening is a pyramid, like what stands in it. The right one has slipped from course to course.
    steps = stair([(96, 206, left - 186, left + 186), (206, 282, left - 186, left + 186), (282, 344, left - 150, left + 150), (344, 452, left - 112, left + 112), (452, 540, left - 72, left + 72)])
    door = gate(DOOR, 126, 282, lean=10)
    slipped = stair([(344, 452, DOOR - 134, DOOR + 170), (452, 540, DOOR - 170, DOOR + 134), (540, 640, DOOR - 120, DOOR + 184)])
    side = [gate(-900, 84, 282, lean=8), gate(1010, 84, 282, lean=8)]
    hall = base(22, rng, [steps, door, slipped, *side], crown=lambda y, k: abs(y - DOOR - 20) < 205)
    corbels(hall, rng, left, ((99, 206, 180), (206, 282, 180), (282, 344, 142), (344, 452, 104), (452, 540, 64)), 206)
    doorway(hall, rng, DOOR, 126, 282, x=514, lean=10, band=62, head=62, over=16, cap=False)
    # Every sweep the walls had moved a little, always to shorten the way.
    nested(hall, rng, DOOR, 126, 282, 3, x=514, step=46, shrink=.84, first=1, drift=(0, 15, 27))
    for z0, z1, shift in ((348, 452, 18), (452, 546, -18), (546, 640, 32)):
        for s in (-1, 1):
            a, b = sorted((DOOR + shift + s * 146, DOOR + shift + s * 214))
            mason.block(hall, (548 - s * 4, (a + b) / 2, (z0 + z1) / 2), (34, (b - a) / 2 - 2, (z1 - z0) / 2 - 2), TRIM, rng, wonky=(0, .008, .012), bevel=6.5, inset=6, grain=44, chips=1)
    mason.block(hall, (560, DOOR, 346), (44, 158, 5), DEEP, rng, bevel=2.5, inset=0, grain=0, chips=1, light=.55)
    # The crates: four, three, two and one, and on the last one lies what somebody will ask for first.
    for k in range(4):
        mason.block(hall, (690, left - 195 + 130 * k, 66), (110, 63.5, 34), DEEP, rng, bevel=5, inset=5, chips=int(rng.random() < .5))
    z = 100.
    for row, (count, h, w) in enumerate(((4, 46, 45), (3, 44, 45), (2, 42, 44), (1, 40, 43))):
        for k in range(count):
            y = left + (k - (count - 1) / 2) * (2 * w + 3)
            f = Frame((652 + 13 * row + rng.uniform(-3, 3), y, z + h), yaw=rng.uniform(-2.5, 2.5))
            supply(hall, rng, f, (42, w, h))
        z += 2 * h + 1
    yard = works.YARDS['abyss']
    works.lantern(hall, (700, left + 4, z + 15), yard, rng, size=1.25, hook=False)
    # Two that did not fit, and a chalk line around everything. It is still wet.
    f = Frame((468, -486, 38), yaw=14)
    supply(hall, rng, f, (34, 37, 36))
    supply(hall, rng, Frame((474, -484, 96), yaw=-6), (22, 26, 21))
    supply(hall, rng, Frame((478, -196, 30), yaw=-12), (28, 31, 29))
    chalk(hall, rng, [(424, -560), (404, -470), (402, -360), (400, -250), (412, -150)])
    for y in (-900, 1010):
        doorway(hall, rng, y, 84, 282, lean=8, band=44)
    for y in (-650, -104, 636, 844, -1110):
        pier(hall, rng, y)
    return hall, homeward(rng)


def chalk(model, rng, line, *, wide=8., z=2.6):
    """A line on the floor. It keeps to the stones."""
    line = np.asarray(line, np.float64)
    t = np.linspace(0, 1, 46)
    at = np.stack([np.interp(t, np.linspace(0, 1, len(line)), line[:, i]) for i in (0, 1)], 1)
    way = np.gradient(at, axis=0)
    side = np.stack([-way[:, 1], way[:, 0]], 1) / np.linalg.norm(way, axis=1, keepdims=True)
    w = wide / 2 * (1 + .28 * np.sin(np.arange(46) * 2.1) * rng.uniform(.5, 1, 46))
    p = np.concatenate([np.column_stack([at + side * w[:, None], np.full(46, z)]), np.column_stack([at - side * w[:, None], np.full(46, z)])])
    i = np.arange(45)
    emit(model, p, np.tile((0, 0, 1.), (92, 1)), np.stack([i, i + 1, i + 47, i + 46], 1), CHALK, rng)


# ── Layer 23: the sand runs up ────────────────────────────────────────────

SAND = Stuff(0xa89a78, 0xb0a07c, vary=(3, .02, .03), line=.2, top=.30, polished=.95, mottle=.03, finish=Finish('Soil'))
GRAIN = Stuff(0xffe9b4, glow=1.7, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
GLASS = Stuff(0xcfe2fb, glow=.55, rough=.2, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
BRONZE = Stuff(0x4c4a4e, 0x5a5048, line=.55, vary=(3, .02, .03), finish=Finish('Bronze'))


def dune(model, x, y, height, stops, *, glow=0., rough=.95, ripple=0., sun=(-.42, .55, .72), under=0.):
    """Sand over a piece of ground. Where the height is below `under`, there is none."""
    xs, ys = np.meshgrid(x, y, indexing='ij')
    z = height(xs, ys)
    n = np.stack([-np.gradient(z, x, axis=0), -np.gradient(z, y, axis=1), np.ones_like(z)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    t = .10 + .80 * np.clip(n @ unit(sun), 0, 1) ** 2
    if ripple:
        # The wind that was here once left lines across the slope.
        t = t + ripple * np.sin((z * .9 + xs * .16 + 5 * np.sin(ys * .021)) * .52) * np.clip(z / 14, 0, 1)
    dye = ramp(stops, t.ravel().astype(np.float32))
    i = np.arange(xs.size).reshape(xs.shape)
    quads = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1)
    keep = np.maximum.reduce([z[:-1, :-1], z[1:, :-1], z[1:, 1:], z[:-1, 1:]]) > under
    used, back = np.unique(quads[keep], return_inverse=True)
    model.join(np.zeros((0, 3), int), back.reshape(-1, 4), point=np.stack([xs, ys, z], -1).reshape(-1, 3)[used], normal=n.reshape(-1, 3)[used], dye=dye[used], polished=rough, glow=glow, wear=.2, finish=Finish('Soil'))


BULB = np.array([(0, 5), (.06, 7), (.13, 18), (.22, 40), (.33, 68), (.45, 93), (.58, 111), (.70, 118), (.82, 117), (.92, 109), (1, 94)], float)


def hourglass(model, rng, at, tall, *, frame=BRONZE, plate_=TRIM):
    """As high as the wall. What is in it falls up."""
    f = Frame(at)
    half = tall / 2 - 34
    r = lambda u: np.interp(u, BULB[:, 0], BULB[:, 1]) * half / 188
    # Two steps of stone below and above, and four bronze posts between them.
    for s in (-1, 1):
        for h, w, d in ((25, 158, 96), (8, 142, 84)):
            cut(model, f, (0, 0, s * (half + h)), (d, w, 8.4), plate_, rng, bevel=4, inset=4 if h > 20 else 0, grain=0, chips=int(rng.random() < .5))
        for x in (-68, 68):
            for h, w in ((0, 13), (-half * .5, 10), (-half + 6, 12)):
                cut(model, f, (x, s * 134, s * h * 0 + h), (w, w, 7), frame, rng, bevel=2.6, inset=0, grain=0)
                if h:
                    cut(model, f, (x, s * 134, -h), (w, w, 7), frame, rng, bevel=2.6, inset=0, grain=0)
            cut(model, f, (x, s * 134, 0), (7.5, 7.5, half), frame, rng, bevel=2, inset=0, grain=0)
    # The glass: only its outline and the light on it. The rest is air.
    u = np.linspace(0, 1, 26)
    for way in (-1, 1):
        for s in (-1, 1):
            tube(model, f(np.stack([0 * u, s * r(u), way * u * half], 1)), 2.3, GLASS, rng, sides=6)
        for angle, a, b, wide in ((-.72, .40, .90, 5.2), (-.42, .56, .80, 2.4), (.95, .52, .88, 2.6)):
            v = np.linspace(a, b, 14)
            tube(model, f(np.stack([-np.cos(angle) * r(v) * .8, np.sin(angle) * r(v), way * v * half], 1)), wide * np.sin(np.linspace(.25, np.pi - .25, 14)), GLASS, rng, sides=6, squash=.4)
        ring = np.linspace(0, 2 * np.pi, 30, endpoint=False)
        for q, w in ((1, 4.4), (0, 3.6)):
            tube(model, f(np.stack([np.cos(ring) * r(q) * .8 * (1 if q else 2), np.sin(ring) * r(q) * (1 if q else 2), 0 * ring + way * (half * q - 3 * q)], 1)), w, frame, rng, closed=True, sides=6, up=(0, 0, 1))
    # Nearly everything is up there already.
    fill = lambda us, way, peak, tip: [(r(q) * .955, way * q * half, 0) for q in us] + [(r(us[-1]) * .955 * k, way * half * (us[-1] + (tip - us[-1]) * (1 - k) ** peak), .0) for k in (.82, .6, .4, .2, .07)] + [(0, way * half * tip, 0)]
    spun(model, f.at, (0, 0, 1), fill(np.linspace(.99, .50, 12), 1, 1.0, .20), SAND, rng, sides=30, u=(1, 0, 0), squash=(.8, 1))
    spun(model, f.at, (0, 0, 1), fill(np.linspace(.99, .86, 5), -1, 1.0, .60), SAND, rng, sides=30, u=(1, 0, 0), squash=(.8, 1))
    tube(model, f([(0, 0, -half * .62), (0, 0, half * .24)]), 2.7, GRAIN, rng, sides=8)
    for _ in range(34):
        t = rng.uniform(-.60, .20)
        w = max(4., r(abs(t)) * .5) * (1 if t < 0 else .6)
        a, q = rng.uniform(0, 2 * np.pi), rng.uniform(.8, 2.2)
        cut(model, f, (np.cos(a) * w * .6, np.sin(a) * w * rng.uniform(.2, 1), t * half), (q, q, q * 1.5), GRAIN, rng, bevel=q * .3, inset=0, grain=0)


def upward(rng):
    """Dunes under a light that comes from nowhere. From every crest a thread of sand climbs into it."""
    made = Model('DeepFar23')
    near, middle = pale(0x20283a, .0), pale(0x4a556e, .22)
    stops = (0x222b42, 0x737a90, 0xe4dac0)
    mist(made, at=(340, 470), wide=520, tall=330, also=((-336, 380, 520, 420, .78),), glow=1.1, base=.22, colors=(0x1b2438, 0x66738f, 0xe2dcca), steps=7)
    for y in range(-1500, 1500, 236):
        mason.block(made, (642, y + rng.uniform(-9, 9), -14), (48, 116, 13), SLAB, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), bevel=5, inset=6)

    def crest(x, y):
        """Ridges that wander away from us, each with a long bright side and a short dark one."""
        d = (y - .42 * (x - 700) + 120 * np.sin(x * .0031 + .8) + 46 * np.sin(y * .0052 + x * .002)) / 640
        p = d - np.floor(d)
        saw = np.where(p < .68, p / .68, (1 - p) / .32)
        return np.interp(x, (690, 900, 1500, 2300, 2740), (-6, 14, 78, 182, 214)) + np.interp(x, (690, 1100, 2740), (14, 62, 96)) * saw ** 1.15
    dune(made, np.linspace(690, 2740, 104), np.linspace(-2100, 2300, 190), crest, stops, glow=.62, sun=(-.25, -.62, .74))
    for x, w in ((1160, 2.6), (1740, 3.2), (1735, 2.2), (2500, 4.2), (2480, 3), (2520, 5)):
        for side in (330 + rng.uniform(-125, 135), -336 + rng.choice((-1, 1)) * rng.uniform(120, 175)):
            y = sight(side, 0, x)[0]
            z = float(crest(x, y))
            tube(made, [(x, y, z - 6), (x, y, z + 5 * w), (x, y + 1, z + 12 * w), (x, y + 5, (z + VAULT) / 2), (x, y, VAULT)], (w * 4.5, w * 1.5, w * .7, w, w * 1.3), GRAIN, rng, sides=8)
    # Another one, half in the sand, that ran out long ago.
    y = sight(322, 0, 2080)[0]
    f = Frame((2080, y, 236), roll=13, size=.62)
    glass = middle.finished(Finish('Crystal'))
    bronze = middle.finished(Finish('Bronze'))
    for s in (-1, 1):
        cut(made, f, (0, 0, s * 176), (70, 128, 13), middle, rng, bevel=4, inset=0, grain=0)
        spun(made, f.at, f.way((0, 0, s)), [(0, 0, 0), *((v * .62 * .84, q * .62 * 166, 0) for q, v in BULB)], glass, rng, sides=18)
        for w in (-1, 1):
            cut(made, f, (0, w * 112, s * 86), (8, 8, 86), bronze, rng, bevel=2, inset=0, grain=0)
    columns(made, rng, [(1650, sight(-336 + s * 205, 0, 1650)[0], 70) for s in (-1, 1)], middle)
    columns(made, rng, [(1500, y, 80) for y in (-1500, -1180, 1420, 1720)], near)
    return made


def layer23(rng):
    left = -336
    case = stair([(96, 452, left - 184, left + 184), (452, 540, left - 184, left + 184)])
    door = gate(DOOR, 126, 282, lean=10)
    middle, r = 466., 116.
    def slant(z, pad):
        # Never cut back more than the frame can hide.
        half, pad = max(r - abs(z - middle), 0), min(pad, 10)
        return (DOOR - half - pad * 1.4, DOOR + half + pad * 1.4) if abs(z - middle) < r + pad else None
    eye = Opening(slant, middle - r, middle + r)
    side = [gate(-900, 84, 282, lean=8), gate(1010, 84, 282, lean=8)]
    hall = base(23, rng, [case, door, eye, *side], crown=lambda y, k: abs(y - DOOR) < 150 and k < 2)
    corbels(hall, rng, left, ((99, 220, 178), (220, 344, 178), (344, 452, 178), (452, 540, 178)), 210)
    for k in range(3):
        mason.block(hall, (700, left - 130 + 130 * k, 68), (112, 64, 32), DEEP, rng, bevel=5, inset=5, chips=int(rng.random() < .5))
    hourglass(hall, rng, (706, left, 318), 432)
    # The window is a square on its corner, two frames deep.
    f = Frame((512, DOOR, middle), roll=45)
    q = r / np.sqrt(2)
    for k, (inner, wide, x, stuff) in enumerate(((q - 2, 30, 0, TRIM), (q - 14, 14, 34, WALL))):
        for a in range(4):
            g = f.then(roll=90 * a)
            corners = [g((x + e, s * w, z)) for e in (0, 46 - 10 * k) for s in (-1, 1) for z, w in ((inner, inner), (inner + wide, inner + wide))]
            mason.hew(hall, corners, stuff, rng, bevel=5 - k, inset=4 if not k else 0, grain=0, chips=0, wonky=(0, 0, .006), hide=())  # A chip follows the axes of the world and would eat a stone that stands on its corner.
    for a in range(4):
        cut(hall, f.then(roll=90 * a), (50, 0, q + 16), (5, q + 32, 15), DEEP, rng, bevel=0, inset=0, grain=0, light=.6)  # No light through the corners.
    doorway(hall, rng, DOOR, 126, 282, x=514, lean=10, band=62, head=62, over=16, cap=False)
    nested(hall, rng, DOOR, 126, 282, 2, x=514, step=46, shrink=.88, first=1)
    # Sand has come through the door, and lies where the wind left it.
    stops = (0x2e2d34, 0x837a66, 0xd2c29c)
    def lie(x, y):
        d = y - (DOOR - 62) + .55 * (x - 600) + 9 * np.sin(x * .05)
        return 150 * np.clip((x - 440) / 150, 0, 1) ** .9 * np.clip(1 - np.where(d < 0, -d / 190, d / 270), 0, 1) ** 1.2 - 3.5
    dune(hall, np.linspace(434, 690, 54), np.linspace(DOOR - 250, DOOR + 260, 100), lie, stops, ripple=.05, sun=(-.3, -.55, .78), under=-3.3)
    lie = lambda x, y: 34 * step(438, 540, x + 9 * np.sin(y * .04)) * np.exp(-((y - left - 60) / 150) ** 2) + 26 * step(448, 540, x) * np.exp(-((y - left + 190) / 60) ** 2) - 3.5
    dune(hall, np.linspace(430, 560, 24), np.linspace(left - 260, left + 230, 60), lie, stops, ripple=.05, sun=(-.3, -.55, .78), under=-3.3)
    yard = works.YARDS['abyss']
    works.lantern(hall, (520, DOOR + 58, 52), yard, rng, size=1.15, hook=True)
    for y in (-900, 1010):
        doorway(hall, rng, y, 84, 282, lean=8, band=44)
    for y in (-650, -104, 622, 830, -1110):
        pier(hall, rng, y)
    return hall, upward(rng)


# ── Layer 24: the names ───────────────────────────────────────────────────

LETTERS = dict(
    A='00 26 40|0822 3222', B='00 06 36 45 33 03|33 42 41 30 00', C='45 36 16 05 01 10 30 41', D='00 06 26 44 42 20 00', E='46 06 00 40|03 33', F='46 06 00|03 33', G='45 36 16 05 01 10 30 41 43 23',
    H='00 06|40 46|03 43', I='10 16', J='36 31 20 10 01', K='00 06|46 03|13 40', L='06 00 40', M='00 06 23 46 40', N='00 06 40 46', O='10 01 05 16 36 45 41 30 10', P='00 06 36 45 44 33 03',
    Q='10 01 05 16 36 45 41 30 10|22 40', R='00 06 36 45 44 33 03|23 40', S='45 36 16 05 14 32 41 30 10 01', T='06 46|26 20', U='06 01 10 30 41 46', V='06 20 46', W='06 10 24 30 46', X='00 46|06 40',
    Y='06 23 46|23 20', Z='06 46 00 40')
ROSTER = ('ALDRIC', 'BRYNN', 'CALDER', 'DAGNA', 'EDRIC', 'FREYA', 'GARETH', 'HILDE', 'INVAR', 'JORA', 'KAEL', 'LYRA', 'MAREN', 'NESSA', 'OSRIC', 'PETRA', 'QUILL', 'RUNA', 'SVEN', 'TILDA')


def carve(model, f, text, high, stuff, rng, *, stroke=.115, lift=.7, light=1.):
    """A name in stone, its middle at the frame. Letters are cut with a flat chisel."""
    pen, strokes = 0., []
    for letter in text:
        wide = 2. if letter == 'I' else 4.
        for line in LETTERS[letter].split('|'):
            points = [(float(q[0]), float(q[1])) if len(q) == 2 else (int(q[:2]) / 10, int(q[2:]) / 10) for q in line.split()]
            strokes += [(np.array(a) + (pen, 0), np.array(b) + (pen, 0)) for a, b in zip(points, points[1:])]
        pen += wide + 1.7
    pen -= 1.7
    k, w = high / 6, high * stroke / 2
    p = []
    for a, b in strokes:
        a, b = (a - (pen / 2, 3)) * (k * .92, k), (b - (pen / 2, 3)) * (k * .92, k)
        way = unit(b - a)
        side = np.array([-way[1], way[0]]) * w
        # Every stroke starts with a blow and runs out.
        p += [a - way * w * 1.1 - side * 1.5, b + way * w * 1.2 - side * .55, b + way * w * 1.2 + side * .55, a - way * w * 1.1 + side * 1.5]
    p = np.column_stack([np.full(len(p), -lift), np.array(p)])
    emit(model, f(p), np.tile(f.way((-1, 0, 0)), (len(p), 1)), np.arange(len(p)).reshape(-1, 4), stuff, rng, light=light)
    return pen * k * .92


def breath(rng):
    """A throat of stone goes away from us, wide and narrow in turns. Beside it stand the walls with all the other names."""
    made = Model('DeepFar24')
    near, middle, away = pale(0x1b2636, .0), pale(0x36526c, .20), pale(0x5f88a2, .40)
    mist(made, at=(350, 172), wide=150, tall=230, also=((350, 500, 420, 260, .86), (-350, 560, 640, 330, .92)), glow=1.12, base=.15, colors=(0x141f30, 0x456c8a, 0xc6e6ea), steps=6)
    for y in range(-1500, 1500, 236):
        mason.block(made, (642, y + rng.uniform(-9, 9), -14), (48, 116, 13), SLAB, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), bevel=5, inset=6)
    a = np.linspace(0, 2 * np.pi, 30, endpoint=False)
    # Laid out as we see it, like the doors of layer 21.
    for k, (x, size) in enumerate(((770, .98), (900, .80), (1050, .74), (1240, .57), (1470, .52), (1760, .38), (2100, .33), (2480, .22))):
        t = (x + 2603) / 3163
        y, z = 350 + 13 * np.sin(k * 1.25), 132 + 40 * (1 - size)
        ring = np.stack([y + 122 * size * np.sign(np.cos(a)) * np.abs(np.cos(a)) ** .72, z + 150 * size * np.sign(np.sin(a)) * np.abs(np.sin(a)) ** .80], 1)
        line = [(x, *sight(*q, x)) for q in ring]
        g = k / 7
        tone = pale(int('%02x%02x%02x' % tuple(int(u + (v - u) * g) for u, v in ((0x26, 0x8c), (0x36, 0xc8), (0x4a, 0xc4))), 16), .06 + .52 * g)
        tube(made, line, (27 * size + 3) * t * (1 + .10 * np.cos(a * 6 + k)), tone, rng, closed=True, sides=10, up=(1, 0, 0), edge=0)
    # A field of them. All the others are full.
    for x, y, w, top, lean, stuff in ((1130, -590, 74, 226, 3, near), (1190, -78, 70, 250, -4, near), (1560, -446, 84, 330, -2.5, middle), (1640, -236, 78, 352, 2, middle), (1700, -760, 90, 340, 3, middle), (2160, -545, 92, 402, 1.5, away), (2260, -330, 84, 436, -2, away), (2320, -90, 92, 410, 3, away)):
        t = (x + 2603) / 3163
        f = Frame((x, sight(y, 0, x)[0], PIT), roll=lean)
        h = top - PIT
        cut(made, f, (0, 0, (h - 46) / 2), (20, w, (h - 46) / 2), stuff, rng, top=(1, .95), bevel=5, inset=0, grain=0)
        cut(made, f, (0, 0, h - 33), (24, w * .72, 12), stuff, rng, bevel=4, inset=0, grain=0)
        cut(made, f, (0, 0, h - 11), (24, w * .42, 9.4), stuff, rng, bevel=4, inset=0, grain=0)
        line = Stuff(0x7fa6bc, glow=stuff.glow + .10, rough=1, line=0, top=0, vary=(0, 0, .03), mottle=0, wear=0, warm=0)
        for r in range(12):
            u = -w * .72
            while u < w * .60:
                q = rng.uniform(4, 13)
                z = h - 66 - 17 * r
                p = f([(-21, u, z), (-21, u + q, z), (-21, u + q, z + 4), (-21, u, z + 4)])
                emit(made, p, np.tile(f.way((-1., 0, 0)), (4, 1)), [(0, 1, 2, 3)], line, rng)
                u += q + rng.choice((3., 3., 11.))
    columns(made, rng, [(1500, y, 80) for y in (-1500, -1180, 1420, 1720)], near)
    return made


NAMELESS = (597., -350., 268.)  # The middle of the empty line, 300 wide and 40 high. The game writes on it.


def layer24(rng):
    left = NAMELESS[1]
    field = stair([(96, 206, left - 202, left + 202), (206, 344, left - 202, left + 202), (344, 452, left - 202, left + 202), (452, 540, left - 178, left + 178), (540, 640, left - 142, left + 142)])
    door = gate(DOOR, 126, 282, lean=10)
    swell = lambda z: .70 + .30 * np.sin(np.pi * np.clip((z - 350) / 262, 0, 1))
    gills = Opening(lambda z, pad: (DOOR - 168 * swell(z) - pad, DOOR + 168 * swell(z) + pad), 352, 640)
    side = [gate(-900, 84, 282, lean=8), gate(1010, 84, 282, lean=8)]
    hall = base(24, rng, [field, door, gills, *side], crown=lambda y, k: abs(y - left) < 190 or abs(y - DOOR) < 175)
    corbels(hall, rng, left, ((99, 220, 198), (220, 344, 198), (344, 452, 198), (452, 546, 172), (546, 640, 134)), 224)
    # The wall of names stands free. It is polished, and the sky of this place lies around it.
    stone = slate(0x2b3344, rough=.46, line=.40, top=.20, vary=(0, 0, 0), mottle=.02, warm=0)
    x = NAMELESS[0] + 3
    for z0, z1, w in ((36, 98, 200), (98, 118, 186)):
        for k in range(3 if z0 < 90 else 1):
            u = w * 2 / (3 if z0 < 90 else 1)
            mason.block(hall, (x + 32, left - w + u * (k + .5), (z0 + z1) / 2), (56 if z0 < 90 else 44, u / 2 - 1, (z1 - z0) / 2 - .6), DEEP if z0 < 90 else TRIM, rng, bevel=4, inset=4, grain=0, chips=int(rng.random() < .4))
    front = Frame((x, left, 0))
    cut(hall, front, (24, 0, 304), (22, 162, 187), stone, rng, bevel=3, inset=0, grain=60)
    for q in (-1, 1):
        for z0, z1 in ((118, 236), (236, 372), (372, 492)):
            cut(hall, front, (18, q * 172, (z0 + z1) / 2), (28, 12.5, (z1 - z0) / 2 - .8), TRIM, rng, bevel=4, inset=0, grain=40, chips=int(rng.random() < .4))
    for z0, z1, w in ((492, 516, 196), (516, 538, 140), (538, 558, 84)):
        cut(hall, front, (16, 0, (z0 + z1) / 2), (34, w, (z1 - z0) / 2 - .8), TRIM, rng, bevel=4.5, inset=4, grain=0, chips=int(rng.random() < .5))
    seal(hall, rng, (x - 23, left, 516), 21, rings=2, stuff=INLAY, turn=45)
    names, k = list(rng.permutation(ROSTER)), 0
    old, fresh = Stuff(0x9fb0c8, rough=.9, vary=(0, 0, .05), line=0, top=0, mottle=0, warm=0, glow=.04), Stuff(0x86f0c8, glow=1.05, rough=1, vary=(0, 0, 0), line=0, top=0, mottle=0, warm=0, wear=0)
    for r in range(5):
        z = 462 - 34 * r
        for c in range(2):
            new = r == 4
            f = Frame((x + 2, left - 76 + 152 * c + rng.uniform(-6, 6), z + rng.uniform(-1.5, 1.5)), roll=rng.uniform(-.8, .8))
            wide = carve(hall, f, names[k], rng.uniform(19, 21.5), fresh if new else old, rng, light=.50 + .12 * r, stroke=.15, lift=.9)
            k += 1
            if new:
                # The last ones are not dry.
                for _ in range(4 - 2 * c):
                    y, h = f.at[1] + rng.uniform(-.42, .42) * wide, rng.uniform(5, 15)
                    emit(hall, [(x + 1, y - 1, z - 8), (x + 1, y + 1, z - 8), (x + 1, y + .6, z - 9 - h), (x + 1, y - .6, z - 9 - h)], np.tile((-1., 0, 0), (4, 1)), [(0, 1, 2, 3)], fresh, rng)
    # One line is still empty. It has been polished for somebody.
    z = NAMELESS[2]
    cut(hall, front, (1, 0, z), (4, 150, 20), slate(0x1b212d, rough=.10, line=.16, top=.06, vary=(0, 0, 0), mottle=0, warm=0), rng, bevel=1.2, inset=0, grain=0)
    for s in (-1, 1):
        cut(hall, front, (0, 0, z + s * 23.4), (6, 157, 3.2), TRIM, rng, bevel=1.4, inset=0, grain=0)
        cut(hall, front, (0, s * 153.6, z), (6, 3.2, 20), TRIM, rng, bevel=1.4, inset=0, grain=0)
    bench(hall, rng, (x - 46, left, 98))
    # Through the slits over the door comes a draught, and goes back again.
    for k in range(-3, 4):
        zs = np.linspace(346, 640, 7)
        for a, b in zip(zs, zs[1:]):
            mid = lambda q: DOOR + 50 * k * swell(q)
            w = lambda q: (11.5 - 1.3 * abs(k)) * (.75 + .45 * swell(q))
            f = 506 + 7 * abs(k) - 16 * (swell((a + b) / 2) - .7)
            mason.hew(hall, [(f + d, mid(q) + s * w(q), q) for d in (0, 54) for s in (-1, 1) for q in (a + .8, b - .8)], TRIM if abs(k) < 3 else WALL, rng, bevel=4, inset=0, grain=0, chips=0, wonky=(0, 0, 0))
    doorway(hall, rng, DOOR, 126, 282, x=514, lean=10, band=62, head=62, over=16, cap=False)
    nested(hall, rng, DOOR, 126, 282, 2, x=514, step=46, shrink=.88, first=1)
    for y in (-900, 1010):
        doorway(hall, rng, y, 84, 282, lean=8, band=44)
    for y in (-664, -92, 622, 830, -1110):
        pier(hall, rng, y)
    return hall, breath(rng)


def bench(model, rng, at):
    """What the mason has left: a plank on two trestles, a lamp, a hammer and a chisel."""
    yard = works.YARDS['abyss']
    x, y, z = at
    for s in (-1, 1):
        for d in (-1, 1):
            works.beam(model, (x + d * 15, y + s * 74, z), (x + d * 7, y + s * 66, z + 62), 6, 6, yard.beam, rng)
        works.beam(model, (x - 14, y + s * 70, z + 24), (x + 14, y + s * 70, z + 24), 4.5, 4.5, yard.beam, rng)
    works.beam(model, (x - 6, y - 96, z + 66), (x - 6, y + 94, z + 66), 17, 6, yard.wood, rng)
    works.beam(model, (x + 11, y - 92, z + 66), (x + 11, y + 97, z + 66), 14, 6, yard.wood, rng)
    works.lantern(model, (x, y - 62, z + 84), yard, rng, size=1.2, hook=True)
    works.beam(model, (x - 8, y + 6, z + 71), (x - 2, y + 44, z + 71), 4, 4, yard.wood, rng)
    mason.block(model, (x - 1, y + 47, z + 74), (12, 6, 6), IRON, rng, bevel=1.6, inset=0, grain=0, chips=0, spin=(8, 0, 0))
    works.beam(model, (x - 10, y + 64, z + 71), (x + 5, y + 82, z + 71), 3.4, 3.4, yard.iron, rng)
    for _ in range(9):
        q = rng.uniform(2.6, 5.5)
        mason.block(model, (x + rng.uniform(-30, -16), y + rng.uniform(-80, 80), z + q * .6), (q, q * 1.3, q * .7), TRIM, rng, spin=(rng.uniform(0, 90), 0, 0), bevel=.8, inset=0, grain=0, chips=1)


# ── Layer 25: the Wailing Reach ───────────────────────────────────────────

PIPE = slate(0x5a6c7e, 0x66707c, vary=(6, .03, .05), line=.40, top=.30)
LIP = slate(0x7a9094, 0x848e8c, vary=(4, .02, .03), line=.42, top=.30)
VOICE = Stuff(0x7ff0c8, glow=1.5, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0)
WAIL = (Paint(0x18242a, 0x67808a, 0xc4d8d4, finish=Finish('Stone'), jitter=0, edge=.46, wear=.3),
        Paint(0x05090c, 0x0c151a, 0x1c2c32, finish=Finish('Stone'), jitter=0, edge=0, wear=0))


def mouth(model, rng, at, high, *, yaw=0., open_=1., fine=2.3, glow=VOICE, paints=None):
    """A face that is nothing but a cry: long, hollow, and with light in its throat. A hundred units high."""
    f = Frame(at, yaw=yaw, size=high / 100)
    q = f.size
    c = Clay(f.at - np.array([30, 40, 62]) * q, f.at + np.array([26, 40, 62]) * q, fine)
    s = Sculpt(c, f)
    s.ball((4, 0, 20), (22, 29, 32), 0, 0)
    s.ball((2, 0, -18), (20, 23, 38), 0, 9)
    for k in (-1, 1):
        s.ball((-13, k * 19, 0), (8, 7, 13), 0, 6)                                                     # Cheekbones, drawn down,
        s.ball((-19, k * 12, 16), (13, 7.6, 9.4), 1000, 1.5, True, (0, 0, k * 22))                     # hollow eyes that slope away,
        s.bar([(-18, k * 4, 30), (-18.5, k * 13, 27.5), (-11, k * 24, 15)], (3.4, 4, 2.6), 0, 3)        # and brows that go with them.
        s.bar([(-17, k * 8, 2), (-15, k * 15.5, -14), (-12, k * 13, -40)], (2.2, 2.6, 1.8), 0, 4)
    s.bar([(-17, 0, 27), (-22, 0, 12), (-23, 0, 6)], (3, 3.4, 4), 0, 3)
    s.ball((-20, 0, -20), (26, 10.5, 21 * open_), 1000, 1.2, True)

    def shade(p, n, dye, part, edge, cavity):
        out = calm(c, p, (paints or WAIL)[0], reach=6.)
        dark = part // 1000 == 1
        out[dark] = linear(0x0a1216)
        # What is in the throat lights its lips from inside.
        v = s.local(p)
        near = np.clip(1.5 - np.hypot(v[:, 1] / 11, (v[:, 2] + 20) / (22 * open_)), 0, 1) * (v[:, 0] > -21)
        return mix(out, np.broadcast_to(linear(0x4fc49c), out.shape), .55 * near * dark)
    model.clay(c, dict(enumerate(paints or WAIL)), shade=shade, keep=lambda p: ((p - f.at) @ f.turned)[:, 0] < 9 * q)
    a = np.linspace(0, 2 * np.pi, 18, endpoint=False)
    if glow is not None:
        ring = np.stack([0 * a - 2, 8.2 * np.cos(a), -20 + 17.5 * open_ * np.sin(a)], 1)
        p = f(np.concatenate([ring, [(1.5, 0, -20)]]))
        i = np.arange(18)
        emit(model, p, np.tile(f.way((-1, 0, 0)), (19, 1)), (), glow, rng, tris=np.stack([i, np.roll(i, -1), np.full(18, 18)], 1))


def pipe(model, rng, at, r, high, *, slot=None, stuff=PIPE, lit=1., low=0., sides=14):
    """One pipe of the throat: turned stone drums, a lip, and a slot that the draught goes over."""
    x, y = at
    cuts = [low]
    while cuts[-1] < high - r * 2.2:
        cuts.append(cuts[-1] + r * rng.uniform(2.6, 4.4))
    cuts = [low + (c - low) * (high - low) / (cuts[-1] - low) for c in cuts] if len(cuts) > 1 else [low, high]
    for k, (a, b) in enumerate(zip(cuts, cuts[1:])):
        q = r * rng.uniform(.975, 1.02)
        spun(model, (x, y, 0), (0, 0, 1), [(q * .93, a + .6, 1), (q, a + 4, .3), (q, a + 9, 0), (q, (a + b) / 2, 0), (q, b - 9, 0), (q, b - 4, .3), (q * .93, b - .6, 1)], stuff, rng, sides=sides, light=(.80 + .24 * (k + 1) / len(cuts)))
    spun(model, (x, y, 0), (0, 0, 1), [(r, high - 2, 0), (r * 1.18, high + 1, 1), (r * 1.2, high + 9, 1), (r * 1.0, high + 13, .8), (r * .74, high + 12, .8), (r * .70, high - 14, 0)], LIP, rng, sides=sides)
    spun(model, (x, y, 0), (0, 0, 1), [(r * .72, high - 6, 0), (0, high - 5.5, 0)], VOICE, rng, sides=sides, light=.9)
    if slot is not None:
        z, h = slot
        f = Frame((x - r, y, z))
        w = r * .46
        for s in (-1, 1):
            cut(model, f, (1, s * (w + 2.6), 0), (5.5, 3, h + 2), LIP, rng, bevel=1.8, inset=0, grain=0)
        cut(model, f, (-1, 0, h + 4.5), (8, w + 8, 4), LIP, rng, bevel=2.2, inset=0, grain=0)
        cut(model, f, (-3, 0, -h - 4.5), (10, w + 8, 4), LIP, rng, bevel=2.2, inset=0, grain=0)
        cut(model, f, (1.5, 0, 0), (2.4, w, h), VOICE if lit else BLACK, rng, bevel=0, inset=0, grain=0)


def reach_(rng):
    """The rest of the throat: rows and rows of pipes, as far as one can hear."""
    made = Model('DeepFar25')
    tones = pale(0x18222f, .02), pale(0x33475f, .20), pale(0x64879e, .40)
    mist(made, at=(330, 455), wide=520, tall=330, also=((-360, 455, 560, 330, .96),), glow=1.12, base=.20, colors=(0x131d2c, 0x4a6f8c, 0xd2ece8), steps=6)
    for y in range(-1500, 1500, 236):
        mason.block(made, (642, y + rng.uniform(-9, 9), -14), (48, 116, 13), SLAB, rng, grain=0, hide=((1, 0, 0), (0, 0, -1)), bevel=5, inset=6)
    for x, step_, r, top, wave, tone in ((1250, 74, 30, 300, 95, tones[0]), (1750, 92, 37, 372, 80, tones[1]), (2350, 116, 46, 420, 66, tones[2])):
        y = -1700. if x < 2000 else -2100.
        while y < (1900 if x < 2000 else 2300):
            wall = (y - 70) / ((x + 2603) / 3163) + 70
            h = min(top + wave * np.sin(y * .0052 + x) * np.cos(y * .0021), VAULT - 20)
            # A gap on both sides of the root lets the light through.
            h -= 120 * np.exp(-((abs(wall - 40) - 420) / 120) ** 2)
            q = r * rng.uniform(.8, 1.12)
            spun(made, (x, y, 0), (0, 0, 1), [(q, PIT + 112, 0), (q, h - 8, 0), (q * 1.2, h - 5, 1), (q * 1.2, h + 6, 1), (q * .8, h + 8, .6), (q * .74, h - 8, 0)], tone, rng, sides=9)
            if x < 2000 and rng.random() < .6:
                z = h - rng.uniform(60, 120)
                a = np.linspace(0, 2 * np.pi, 14, endpoint=False)
                for k, (wide, tall, tint, glow) in enumerate(((.42, 30, 0x0b141c, 0.), (.25, 21, 0x7ff0c8, .85 if x < 1500 else .6))):
                    ring = np.stack([0 * a + x - q - 1.5 - k, y + q * wide * np.cos(a), z + tall * np.sin(a)], 1)
                    emit(made, np.concatenate([ring, [(x - q - 1.5 - k, y, z)]]), np.tile((-1., 0, 0), (15, 1)), (), Stuff(tint, glow=glow, rough=1, line=0, top=0, vary=(0, 0, 0), mottle=0, wear=0, warm=0), rng,
                         tris=np.stack([np.arange(14), np.roll(np.arange(14), -1), np.full(14, 14)], 1))
            y += step_ * rng.uniform(.92, 1.1)
    return made


def layer25(rng):
    # Nobody has cut this wall. The pipes are the wall, and over them it is open.
    fan = lambda y: 250 + 350 * np.exp(-(max(abs(y - 30) - 90, 0) / (205. if y < 30 else 300.)) ** 2)
    low, high = -590., 604.
    open_ = Opening(lambda z, pad: (low - pad, high + pad), -40, 640)
    side = [gate(-900, 84, 282, lean=8), gate(1010, 84, 282, lean=8)]
    hall = base(25, rng, [open_, *side], crown=lambda y, k: low - 20 < y < high + 20)
    # Two rows: thick ones in front, thin ones that fill the gaps behind them.
    door = lambda y, w: abs(y - DOOR) < 128 + w
    y, k = low + 24, 0
    while y < high - 10:
        r = 25 + 9 * np.exp(-((abs(y - 30) - 120) / 220.) ** 2) + rng.uniform(-2, 2)
        y += r
        h = min(fan(y) + rng.uniform(-14, 14), 612)
        if abs(y - 45) > 92:
            under = 360. if door(y, r * .4) else 0.
            pipe(hall, rng, (566 + rng.uniform(-4, 4), y), r, max(h, under + 60), low=under, slot=(under + (max(h, under + 60) - under) * rng.uniform(.62, .74), rng.uniform(15, 24)) if k % 2 == 0 and not under and not any(abs(y - m[0]) < m[2] * .42 for m in CHOIR) else None)
        y += r + 1.5
        k += 1
    y = low + 10
    while y < high:
        r = rng.uniform(14, 18)
        if abs(y - 45) > 60 and not door(y, 0):
            pipe(hall, rng, (612, y), r, min(fan(y) - 34 + 60 * np.sin(y * .05), 600), stuff=DEEP, sides=9)
        y += 2 * r + 2
    # The choir. Every one of them holds the same note.
    for y, z, h, turned, wide in CHOIR:
        mouth(hall, rng, (532 - .05 * h, y, z), h, yaw=turned, open_=wide)
    # A foot of three steps runs along the wall.
    for z0, z1, f in ((0, 22, 508), (22, 42, 520)):
        y = low - 30
        while y < high + 20:
            w = rng.uniform(110, 190)
            for a, b in ((y, min(y + w, DOOR - 136)), (max(y, DOOR + 136), y + w)):
                if b - a > 24:
                    mason.block(hall, (f + 40, (a + b) / 2, (z0 + z1) / 2), (40, (b - a) / 2 - 1.5, (z1 - z0) / 2 - .8), DEEP if z0 == 0 else TRIM, rng, wonky=(0, .01, .02), bevel=5, inset=4, grain=44, chips=int(rng.random() < .4))
            y += w
    doorway(hall, rng, DOOR, 104, 282, x=500, lean=10, band=52, deep=84, head=62, over=14, cap=True)
    nested(hall, rng, DOOR, 104, 282, 4, x=500, step=40, shrink=.84, first=1, light=.8)
    mason.block(hall, (690, DOOR, 100), (6, 100, 104), BLACK, rng, bevel=0, inset=0, grain=0, chips=0, hide=())
    # Whatever leads the choir stands at the end of the passage. No lamp reaches it, so it carries a little light of its own.
    mouth(hall, rng, (672, DOOR + 4, 104), 96, open_=1.1, paints=(Paint(0x0a1518, 0x2c4c50, 0x6a9a94, finish=Finish('Stone'), jitter=0, edge=.4, wear=0, glow=.30), WAIL[1]))
    for y in (-900, 1010):
        doorway(hall, rng, y, 84, 282, lean=8, band=44)
    for y in (-650, 664, 860, -1110):
        pier(hall, rng, y)
    return hall, reach_(rng)


# Where the mouths are: y, z, how high, which way they look, and how far they are open.
CHOIR = ((-196, 330, 176, -10, 1.0), (-318, 214, 142, -6, .92), (-420, 176, 118, -2, 1.05), (-506, 146, 96, 4, .9), (238, 476, 150, 8, 1.0), (350, 418, 112, 6, .9), (548, 226, 122, 10, .95))


# ── Light ──────────────────────────────────────────────────────────────────

MOON = 0xc6d8f8


def beam(at, through, candela, wide, *, color=MOON, soft=6, role='K', blend=.25):
    """Light from the far place, with a sharp edge, so that it can draw what it passes."""
    return Lamp(at, color, candela * rig.BALL, soft, 'SPOT', aim=np.subtract(through, at), shape=(np.radians(2 * wide), blend), role=role)


def lights(layer):
    lamps = [rig.key('abyss', .55), rig.card('abyss', 1.6)] + [rig.lantern('abyss', (66, y, 205), 1.2) for y in (-172, 172)]
    if layer == 19:
        lamps += [beam((880, 452, 725), (560, 352, 440), 220, 34), rig.window('abyss', DOOR, 120, 190, 200, 2.2, x=690)]
        lamps += [beam((322, -500, 606), (520, -346, 372), 78, 38, role='A', soft=6, blend=.5)]
        lamps += [rig.window('abyss', -900, 140, 160, 280, 2.2), rig.window('abyss', 1010, 140, 160, 280, 2.2)]
    if layer == 20:
        lamps += [beam((900, 380, 640), (560, 352, 470), 150, 34), rig.window('abyss', DOOR, 130, 200, 230, 2.4, x=690)]
        # Down there is their sky.
        lamps += [beam((628, -452, 128), (720, -300, 400), 92, 58, role='A', soft=8, blend=.6), rig.torch('abyss', (672, -436, 420), .40)]
        lamps += [rig.window('abyss', -900, 140, 160, 280, 2.2), rig.window('abyss', 1010, 140, 160, 280, 2.2)]
    if layer == 21:
        lamps += [beam((900, 420, 640), (560, 372, 400), 140, 36), rig.window('abyss', 369, 230, 380, 420, 1.5, x=700)]
        lamps += [beam((626, -400, 588), (752, -326, 330), 66, 62, role='A', soft=9, blend=.6), rig.window('abyss', -334, 330, 330, 380, 1.2, x=900)]
        lamps += [rig.window('abyss', -900, 140, 160, 280, 2.2), rig.window('abyss', 1070, 140, 160, 280, 2.2)]
    if layer == 22:
        lamps += [beam((890, 440, 655), (560, 372, 470), 195, 34), rig.window('abyss', DOOR + 12, 120, 190, 200, 2.2, x=700)]
        lamps += [beam((330, -420, 560), (640, -336, 210), 70, 26, role='A', soft=8, blend=.8), rig.torch('abyss', (612, -334, 476), 1.0)]
        lamps += [rig.window('abyss', -900, 140, 160, 280, 2.2), rig.window('abyss', 1010, 140, 160, 280, 2.2)]
    if layer == 23:
        lamps += [beam((880, 420, 660), (560, 352, 470), 185, 30), rig.window('abyss', DOOR, 180, 190, 150, 2.6, x=690)]
        lamps += [beam((330, -470, 590), (690, -336, 330), 95, 34, role='A', soft=7, blend=.6), rig.torch('abyss', (486, DOOR + 40, 84), .55)]
        lamps += [rig.window('abyss', -900, 140, 160, 280, 2.2), rig.window('abyss', 1010, 140, 160, 280, 2.2)]
    if layer == 24:
        lamps += [beam((900, 402, 690), (560, 352, 480), 290, 30), rig.window('abyss', DOOR, 130, 200, 220, 2.2, x=690, color=0xb4f0e0)]
        lamps += [beam((330, -500, 600), (600, -346, 330), 85, 34, role='A', soft=8, blend=.6), rig.torch('abyss', (528, -412, 184), .6)]
        lamps += [rig.window('abyss', -900, 140, 160, 280, 2.2), rig.window('abyss', 1010, 140, 160, 280, 2.2)]
    if layer == 25:
        # The core stands at the foot of the root, and everything here is lit by its voice.
        lamps[0] = rig.key('abyss', .35)
        lamps += [Lamp((250, 62, 96), MINT, 11 * rig.BALL, 20, role='C'), beam((880, -330, 640), (560, -300, 470), 260, 40, color=0xc8f4e6), beam((880, 420, 660), (560, 352, 500), 260, 34, color=0xc8f4e6)]
        lamps += [Lamp((330, -470, 560), 0xb8f0de, 60 * rig.BALL, 8, 'SPOT', aim=(200, 170, -250), shape=(np.radians(76), .6), role='A')]
        lamps += [rig.window('abyss', -900, 140, 160, 280, 2.2, color=0xaeeadb), rig.window('abyss', 1010, 140, 160, 280, 2.2, color=0xaeeadb)]
    return lamps


def build(layer):
    rng = np.random.default_rng(1900 + layer)
    hall, far = {19: layer19, 20: layer20, 21: layer21, 22: layer22, 23: layer23, 24: layer24, 25: layer25}[layer](rng)
    return dict(hall=hall, far=far, lamps=lights(layer))

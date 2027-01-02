"""Hard things are cut from planes: stones, rock, timber, crystal and iron.

Every piece starts as a hull, loses a few corners, and gets a wide bevel with a
darker ring beside it. Those strips are real faces, so a painted edge stays as
crisp as a brush stroke at the distance of the game's camera.
"""
import colorsys
from copy import copy
from dataclasses import replace

from fabrics import Fabric, require_fabric

import bmesh
import bpy
import numpy as np

from . import noise
from .kit import Surface, surface

COOL = np.array([.15, .18, .31], np.float32)  # What a shadow mixes with. Never black.
MAIN, BEVEL, CHIP, RING = range(4)
_scratch = None


def srgb(color):
    return np.array([(color >> 16) & 255, (color >> 8) & 255, color & 255], np.float32) / 255


def to_linear(c):
    return np.where(c <= .04045, c / 12.92, ((np.maximum(c, 0) + .055) / 1.055) ** 2.4).astype(np.float32)


class Stuff(Surface):
    """A material as a painter mixes it: one base, one odd neighbour, one light."""

    def __init__(self, base, odd=None, *, rough=.86, metal=0., spec=None, wear=1., vary=(5, .035, .055), line=.24, top=.28, band=.10, warm=1., glow=0., often=.1,
                 mottle=.05, tip=None, ember=0., finish=None, polished=None):
        self.base, self.odd, self.wear = base, odd, wear
        self.finish = finish
        self.rough, self.metal, self.spec, self.selector = surface(rough, metal, spec, finish, polished)
        self.vary, self.line, self.top, self.band, self.warm, self.glow, self.often, self.mottle = vary, line, top, band, warm, glow, often, mottle
        self.tip, self.ember = tip, ember

    def along(self, way):
        """The packed projection follows the closest local axis of this piece."""
        if self.finish is None or self.finish.name not in ('Wood', 'Bark', 'Cord', 'Braid'):
            return self
        axis = way if isinstance(way, str) else 'xyz'[np.argmax(np.abs(way))]
        if axis == self.finish.axis:
            return self
        other = copy(self)
        other.finish = replace(self.finish, axis=axis)
        other.selector = other.finish.selector
        return other

    def draw(self, rng):
        """The tone of one piece. Most are calm and a few are not."""
        c = srgb(self.base)
        if self.odd is not None and rng.random() < self.often * 2:
            c = c + (srgb(self.odd) - c) * (1. if rng.random() < .5 else .5)
        h, s, v = colorsys.rgb_to_hsv(*np.clip(c, 0, 1))
        r = rng.normal(0, 1, 3) * np.array([self.vary[0] / 360, self.vary[1], self.vary[2]])
        return np.array(colorsys.hsv_to_rgb((h + r[0]) % 1, np.clip(s + r[1], 0, .95), np.clip(v + r[2], .05, .95)), np.float32)

    def paint(self, tone, p, n, t, edge, chip, seed):
        lit, under = np.clip(n[:, 2], 0, 1), np.clip(-n[:, 2], 0, 1)
        halo, line = np.clip(1 - np.abs(edge - .35) / .25, 0, 1), np.clip((edge - .6) / .3, 0, 1)
        blot = noise.value(p * .021 + seed % 97, 5)
        blot = np.round(blot * 3) / 3 * .6 + blot * .4  # Strokes, not clouds.
        level = (.86 + .20 * t) * (1 + self.top * lit - .22 * under - self.band * halo + self.line * line * (.35 + .65 * np.clip(.4 + n[:, 2] - .25 * n[:, 0], 0, 1)) + .10 * chip + self.mottle * blot)
        c = tone * level[:, None]
        if self.tip is not None:
            c = c + (srgb(self.tip) - c) * (np.clip(t, 0, 1) ** 1.6)[:, None]
        c = c * (1 + np.outer(lit + .5 * line, np.array((.05, .01, -.06), np.float32) * self.warm))
        k = np.clip(.35 * under, 0, .55)[:, None]
        return to_linear(np.clip(c * (1 - k) + COOL * k, .02, .98))


class Textile(Stuff):
    """Keep the painter's two dyes, light and edge strokes on a named fabric."""
    def __init__(self, base, odd=None, *, fabric=Fabric('Canvas'), **style):
        finish = require_fabric(fabric, 'Deep textile')
        super().__init__(base, odd, finish=finish, **style)


def turn(yaw=0., pitch=0., roll=0.):
    y, p, r = np.radians([yaw, pitch, roll])
    z = np.array([[np.cos(y), -np.sin(y), 0], [np.sin(y), np.cos(y), 0], [0, 0, 1]])
    q = np.array([[np.cos(p), 0, -np.sin(p)], [0, 1, 0], [np.sin(p), 0, np.cos(p)]])
    x = np.array([[1, 0, 0], [0, np.cos(r), -np.sin(r)], [0, np.sin(r), np.cos(r)]])
    return z @ q @ x


def _cut(bm, at, way, role=CHIP):
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    made = bmesh.ops.bisect_plane(bm, geom=geom, dist=.02, plane_co=at, plane_no=way, clear_outer=True)
    edges = [e for e in made['geom_cut'] if isinstance(e, bmesh.types.BMEdge)]
    if len(edges) > 2:
        for face in bmesh.ops.contextual_create(bm, geom=edges)['faces']:
            face.material_index = role


def _finish(bm, model, stuff, rng, *, bevel, inset, grain, hide, order, low=None, high=None, tone=None, soft=False, light=1.):
    """Bevel, ring, light grid and paint. Then the piece joins the model."""
    global _scratch
    bmesh.ops.dissolve_degenerate(bm, dist=min(3., .4 * bevel + .3), edges=bm.edges[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    planes = [(np.array(f.normal), float(f.normal.dot(f.verts[0].co))) for f in bm.faces]
    box = [end([v.co for v in bm.verts], axis=0) for end in (np.min, np.max)]
    if bevel > 0:
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, offset_type='OFFSET', segments=1, profile=.5, affect='EDGES', clamp_overlap=True, material=BEVEL)
        # A short edge can throw a bevel far out. The hull holds it back, and between two sharp planes the box does.
        for v in bm.verts:
            for n, w in planes:
                over = float(n @ np.array(v.co)) - w
                if over > .3:
                    v.co -= type(v.co)(n * over)
            v.co = np.clip(v.co, *box)
    for way in hide:
        gone = [f for f in bm.faces if f.normal.dot(way) > .86]
        bmesh.ops.delete(bm, geom=gone, context='FACES')
    # Overlapping strips on a small face may turn over. They keep its direction.
    home = bm.faces.layers.int.new('home')
    ways = [(0, 0, 0)]
    for f in bm.faces:
        if f.material_index != BEVEL:
            f[home] = len(ways)
            ways.append(tuple(f.normal))
    if inset > 0:
        faces = [f for f in bm.faces if f.material_index in (MAIN, CHIP) and f.calc_area() > 11 * inset * inset]
        chips = {f for f in faces if f.material_index == CHIP}
        faces = [f for f in faces if f not in chips]
        if faces:
            for face in bmesh.ops.inset_individual(bm, faces=faces, thickness=inset, use_even_offset=True)['faces']:
                face.material_index = RING
            # An even ring on a sliver runs far past it.
            for v in bm.verts:
                v.co = np.clip(v.co, *box)
    if grain > 0:
        for axis in range(3):
            faces = [f for f in bm.faces if f.material_index != BEVEL and abs(f.normal[axis]) < .8]
            if not faces:
                continue
            at = [v.co[axis] for f in faces for v in f.verts]
            a, b = min(at), max(at)
            count = int((b - a) / grain)
            way = [0, 0, 0]
            way[axis] = 1
            for i in range(1, count + 1):
                co = [0, 0, 0]
                co[axis] = a + (b - a) * i / (count + 1)
                live = [f for f in bm.faces if f.material_index != BEVEL and abs(f.normal[axis]) < .8]
                geom = list({x for f in live for x in (*f.verts, *f.edges)}) + live
                bmesh.ops.bisect_plane(bm, geom=geom, dist=.3, plane_co=co, plane_no=way)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    if _scratch is None or _scratch.name not in bpy.data.meshes:
        _scratch = bpy.data.meshes.new('Stone')
    data = _scratch
    bm.faces.index_update()
    owner = np.fromiter((f[home] for f in bm.faces), np.int32, len(bm.faces))
    bm.to_mesh(data)
    bm.free()
    if not len(data.polygons):
        return
    co = np.empty(len(data.vertices) * 3, np.float32)
    data.vertices.foreach_get('co', co)
    co = co.reshape(-1, 3)
    index = np.empty(len(data.loops), np.int32)
    data.loops.foreach_get('vertex_index', index)
    count = len(data.polygons)
    size, role = np.empty(count, np.int32), np.empty(count, np.int32)
    area, way = np.empty(count, np.float32), np.empty(count * 3, np.float32)
    data.polygons.foreach_get('loop_total', size)
    data.polygons.foreach_get('material_index', role)
    data.polygons.foreach_get('area', area)
    data.polygons.foreach_get('normal', way)
    way = way.reshape(-1, 3)
    owned = np.asarray(ways, np.float32)[owner]
    turned = (owner > 0) & ((way * owned).sum(1) < 0)
    way = np.where((owner > 0)[:, None], owned, way)
    face = np.repeat(np.arange(count), size)
    r = role[face]
    q = np.round(way * 12).astype(np.int64)
    flat = (q[:, 0] + 40) * 10000 + (q[:, 1] + 40) * 100 + q[:, 2] + 40
    group = np.where((r == BEVEL) & (not soft), -1, 0 if soft else flat[face])
    keys, back = np.unique(np.stack([index, group], 1), axis=0, return_inverse=True)
    back = back.ravel()
    normal = np.zeros((len(keys), 3), np.float32)
    np.add.at(normal, back, way[face] * (area[face] * (1. if soft else 1.))[:, None])
    if not soft:
        # A bevel bends from one large face to the next.
        near = np.zeros((len(co), 3), np.float32)
        big = r != BEVEL
        np.add.at(near, index[big], way[face[big]] * area[face[big]][:, None])
        strip = keys[:, 1] == -1
        lean = near[keys[strip, 0]]
        ok = np.linalg.norm(lean, axis=1) > 1e-4
        fixed = normal[strip]
        fixed[ok] = lean[ok]
        normal[strip] = fixed
    normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-6)
    p = co[keys[:, 0]]
    edge = np.zeros(len(keys), np.float32)
    touch = np.zeros(len(co), bool)
    touch[index[r == BEVEL]] = True
    ring = np.zeros(len(keys), bool)
    ring[back[r == RING]] = True
    edge[ring & touch[keys[:, 0]]] = .35
    edge[keys[:, 1] == -1] = 1.
    chip = np.zeros(len(keys), np.float32)
    chip[back[r == CHIP]] = 1
    low = p[:, 2].min() if low is None else low
    high = p[:, 2].max() if high is None else high
    t = np.clip((p[:, 2] - low) / max(high - low, 1), 0, 1)
    seed = int(rng.integers(1 << 20))
    tone = stuff.draw(rng) if tone is None else tone
    dye = stuff.paint(tone, p, normal, t, edge, chip, seed) * light
    start = np.cumsum(size) - size
    for i in np.flatnonzero(turned):
        back[start[i]:start[i] + size[i]] = back[start[i]:start[i] + size[i]][::-1]
    three, four = size == 3, size == 4
    tris = back[start[three][:, None] + np.arange(3)] if three.any() else np.zeros((0, 3), int)
    quads = back[start[four][:, None] + np.arange(4)] if four.any() else np.zeros((0, 4), int)
    model.join(tris, quads, point=p, normal=normal, dye=dye, rough=np.clip(stuff.rough - .08 * (edge > .9), .2, .98), metal=stuff.metal, glow=stuff.glow, spec=stuff.spec, selector=stuff.selector,
               wear=stuff.wear, ember=stuff.ember, order=order)


_FACES = ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3))
_SIGNS = np.array([[(i >> 2 & 1) * 2 - 1, (i >> 1 & 1) * 2 - 1, (i & 1) * 2 - 1] for i in range(8)], np.float32)


def _sides(corners, i):
    """Which way the three faces at one corner look. A wedge or a turned stone has its own."""
    edges = corners[[i ^ 4, i ^ 2, i ^ 1]] - corners[i]
    ways = np.cross(edges[[1, 2, 0]], edges[[2, 0, 1]])
    ways *= -np.sign((ways * edges).sum(1))[:, None]
    return ways / np.linalg.norm(ways, axis=1)[:, None]


def hew(model, corners, stuff, rng, *, bevel=5.5, inset=5., grain=26., chips=None, bite=(.16, .30), wonky=(0., .05, .07), hide=((1, 0, 0),), order=0., tone=None, low=None, high=None,
        light=1.):
    """A block from its eight corners: x, then y, then z, each low before high."""
    corners = np.asarray(corners, np.float64).copy()
    size = np.abs(corners.max(0) - corners.min(0))
    h = np.sort(size)[1]
    corners += rng.uniform(-1, 1, (8, 3)) * size.min() * 0 + rng.uniform(-1, 1, (8, 3)) * np.minimum(size, 60) * np.asarray(wonky)
    bm = bmesh.new()
    verts = [bm.verts.new(c) for c in corners]
    for f in _FACES:
        bm.faces.new([verts[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    middle = corners.mean(0)
    count = rng.choice([0, 1, 2, 3], p=[.3, .4, .2, .1]) if chips is None else chips
    front = [i for i in range(8) if _SIGNS[i][0] < 0]
    for _ in range(count):
        # Damage sits where stones get hurt: at the corners in front, mostly above.
        i = rng.choice([k for k in front if _SIGNS[k][2] > 0]) if rng.random() < .7 else rng.choice(front)
        way = rng.uniform(.25, 1, 3) * (1.2, 1, 1) @ _sides(corners, i)
        way /= np.linalg.norm(way)
        _cut(bm, corners[i] - way * h * rng.uniform(*bite), way)
    _finish(bm, model, stuff, rng, bevel=min(bevel, .22 * size.min()), inset=inset, grain=grain, hide=hide, order=order, tone=tone, low=low, high=high, light=light)


def hull(model, points, stuff, rng, *, bevel=5.5, inset=5., grain=26., chips=0, bite=(.16, .30), wonky=(0., 0., 0.), hide=((1, 0, 0),), order=0., tone=None, low=None, high=None, light=1.):
    """The tightest stone around any points, with the same edges and paint as a hewn one."""
    points = np.asarray(points, np.float64).copy()
    size = np.abs(points.max(0) - points.min(0))
    points += rng.uniform(-1, 1, points.shape) * np.minimum(size, 60) * np.asarray(wonky)
    bm = bmesh.new()
    verts = [bm.verts.new(c) for c in points]
    made = bmesh.ops.convex_hull(bm, input=verts, use_existing_faces=False)
    inner = {v for v in (*made['geom_interior'], *made['geom_unused']) if isinstance(v, bmesh.types.BMVert) and v.is_valid and not v.link_faces}
    bmesh.ops.delete(bm, geom=list(inner), context='VERTS')
    bmesh.ops.dissolve_limit(bm, angle_limit=.03, verts=bm.verts[:], edges=bm.edges[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    middle = points.mean(0)
    h = np.sort(size)[1]
    out = [np.array(v.co) for v in bm.verts if v.co.x < middle[0] or v.co.z > middle[2]]
    for _ in range(chips):
        at = out[int(rng.integers(len(out)))]
        way = (at - middle) / np.maximum(size, 1)
        way = way / np.linalg.norm(way) + rng.uniform(-.3, .3, 3)
        way /= np.linalg.norm(way)
        _cut(bm, at - way * h * rng.uniform(*bite) * .6, way)
    _finish(bm, model, stuff, rng, bevel=min(bevel, .22 * size.min()), inset=inset, grain=grain, hide=hide, order=order, tone=tone, low=low, high=high, light=light)


def block(model, middle, half, stuff, rng, *, spin=(0, 0, 0), taper=0., **how):
    corners = _SIGNS * np.asarray(half, np.float64)
    if taper:
        corners[:, :2] *= 1 - taper * (corners[:, 2:] > 0)
    rotation = turn(*spin)
    stuff = stuff.along(rotation[:, np.argmax(half)])
    hew(model, corners @ rotation.T + np.asarray(middle), stuff, rng, **how)


def rock(model, at, size, stuff, rng, *, squash=(1, 1, .75), cuts=11, lean=None, bevel=None, inset=0., grain=30., hide=((0, 0, -1),), order=0., spin=None, tone=None, low=None, high=None,
         light=1., flat=.0):
    """A boulder or a piece of cliff. Cuts share a lean, so that a face of them flows."""
    bm = bmesh.new()
    size = np.asarray(size, np.float64) * np.asarray(squash) if np.ndim(size) == 0 else np.asarray(size, np.float64)
    R = turn(rng.uniform(0, 360) if spin is None else spin, 0, 0)
    corners = (_SIGNS * 1.02) * size
    verts = [bm.verts.new(R @ c + np.asarray(at)) for c in corners]
    for f in _FACES:
        bm.faces.new([verts[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    ways = []
    tries = 0
    while len(ways) < cuts and tries < 200:
        tries += 1
        n = rng.normal(size=3) * (1.25, 1, .85)
        if lean is not None:
            n = n + np.asarray(lean) * .8
        n /= np.linalg.norm(n)
        if any(n @ w > .80 for w in ways):
            continue
        ways.append(n)
        world = R @ (n / size)
        world /= np.linalg.norm(world)
        reach = np.linalg.norm(n * size)
        _cut(bm, np.asarray(at) + world * reach * rng.uniform(.74, .96), world, MAIN)
        if not bm.faces:
            bm.free()
            return
    _finish(bm, model, stuff, rng, bevel=float(np.clip(.10 * size.min(), 1.5, 8)) if bevel is None else bevel, inset=inset, grain=grain, hide=hide, order=order, tone=tone, low=low, high=high,
            light=light)


def crystal(model, foot, way, r, long, stuff, rng, *, sides=6, order=0., tone=None):
    """An uneven prism whose tip is cut by three planes."""
    way = np.asarray(way, np.float64) / np.linalg.norm(way)
    u = np.cross(way, (.3, .9, .2))
    u /= np.linalg.norm(u)
    v = np.cross(way, u)
    bm = bmesh.new()
    angles = np.cumsum(rng.uniform(.7, 1.3, sides))
    angles = angles / angles[-1] * 2 * np.pi + rng.uniform(0, 1)
    q = rng.uniform(.82, 1.12, sides) * r
    foot = np.asarray(foot, np.float64)
    rings = []
    for k, (t, w) in enumerate(((0, .74), (.18, 1.), (1., .80))):
        rings.append([bm.verts.new(foot + way * long * t + (u * np.cos(a) + v * np.sin(a)) * q[i] * w) for i, a in enumerate(angles)])
    for a, b in zip(rings, rings[1:]):
        for i in range(sides):
            bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
    bm.faces.new(rings[-1])
    bm.faces.new(rings[0][::-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    tip = foot + way * long
    for k in range(3):
        a = k * 2.1 + rng.uniform(-.4, .4)
        n = way * rng.uniform(.55, .9) + (u * np.cos(a) + v * np.sin(a))
        n /= np.linalg.norm(n)
        _cut(bm, tip + way * r * rng.uniform(-.2, .25) + (u * np.cos(a) + v * np.sin(a)) * r * .16, n, MAIN)
    ends = np.array([foot, tip])
    _finish(bm, model, stuff, rng, bevel=min(2.2, r * .16), inset=0, grain=max(10, r * .8), hide=(), order=order, tone=tone, low=ends[:, 2].min(), high=ends[:, 2].max() + .01)


def lathe(model, at, profile, stuff, rng, *, sides=20, order=0., turned=0., lean=(0, 0), flutes=0, deep=0., tone=None, wobble=.0, back=True, low=None, high=None):
    """A turned form: (radius, height, edge) from bottom to top. Edge 1 is a painted rim."""
    profile = np.asarray(profile, np.float32)
    rows = len(profile)
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False) + turned
    if not back:
        a = np.linspace(np.pi * .42, np.pi * 1.58, sides)
    r = profile[:, 0][:, None] * (1 + wobble * np.sin(a * 2 + turned * 3)[None])
    if flutes:
        r = r - deep * np.clip(np.cos(a * flutes), -.35, 1)[None] * (profile[:, 2] < .5)[:, None]
    z = profile[:, 1][:, None] + np.zeros_like(a)[None]
    x = np.cos(a)[None] * r + at[0] + lean[0] * profile[:, 1][:, None]
    y = np.sin(a)[None] * r + at[1] + lean[1] * profile[:, 1][:, None]
    p = np.stack([x, y, z + at[2]], -1).astype(np.float32)
    i = np.arange(rows * sides).reshape(rows, sides)
    j = np.roll(i, -1, 1) if back else i[:, 1:]
    i2 = i if back else i[:, :-1]
    quads = np.stack([i2[:-1], j[:-1], j[1:], i2[1:]], -1).reshape(-1, 4)
    flat = p.reshape(-1, 3)
    fn = np.cross(flat[quads[:, 1]] - flat[quads[:, 0]], flat[quads[:, 3]] - flat[quads[:, 0]])
    n = np.zeros_like(flat)
    for k in range(4):
        np.add.at(n, quads[:, k], fn)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    edge = np.repeat(profile[:, 2], sides)
    low = flat[:, 2].min() if low is None else low
    high = flat[:, 2].max() if high is None else high
    t = np.clip((flat[:, 2] - low) / max(high - low, 1), 0, 1)
    tone = stuff.draw(rng) if tone is None else tone
    dye = stuff.paint(tone, flat, n, t, edge, np.zeros(len(flat), np.float32), int(rng.integers(1 << 20)))
    model.join(np.zeros((0, 3), int), quads, point=flat, normal=n, dye=dye, rough=stuff.rough, metal=stuff.metal, glow=stuff.glow, spec=stuff.spec, selector=stuff.selector, wear=stuff.wear, ember=stuff.ember,
               order=order)


# ── Walls, floors and columns ──────────────────────────────────────────────

def courses(model, rng, stuff, x, y0, y1, z0, z1, *, deep=30., tall=(50, 78), long=(1.4, 2.4), hole=None, gap=4., proud=6., tilt=2., gone=0., order=0., fade=(.84, 1.02), **how):
    """A wall. `hole(y, z, half width, half height)` keeps a place free."""
    z = z0
    row = 0
    while z < z1 - 10:
        h = min(rng.uniform(*tall), z1 - z)
        if z1 - z - h < tall[0] * .55:
            h = z1 - z
        y = y0 - rng.uniform(0, h * 1.6)
        while y < y1:
            w = h * rng.uniform(*long)
            mid = np.array([x + rng.normal(0, .5) * proud + deep / 2, y + w / 2, z + h / 2])
            if not (hole and hole(mid[1], mid[2], w / 2, h / 2)) and rng.random() >= gone:
                block(model, mid, (deep / 2, (w - gap) / 2, (h - gap) / 2), stuff, rng, spin=(rng.normal(0, .4) * tilt, rng.normal(0, .5) * tilt, rng.normal(0, .45) * tilt), order=order,
                      light=fade[0] + (fade[1] - fade[0]) * (mid[2] - z0) / max(z1 - z0, 1), **how)
            y += w
        z += h
        row += 1


def crown(half, rise):
    r = half * rise
    return float(np.sqrt(r * r - (r - half) ** 2))


def in_arch(y, z, half, spring, rise, pad=0.):
    """Whether a point lies in a pointed opening around y = 0."""
    y = abs(y)
    if z <= spring:
        return y < half + pad
    r = half * rise
    return np.hypot(y + r - half, z - spring) < r + pad


def arch(model, rng, stuff, x, y, spring, half, *, rise=1.15, band=46., deep=44., count=9, jamb=True, foot=0., key=True, gap=3., proud=8., order=0., keystuff=None, **how):
    """Wedge stones round an opening, and dressed stones down to the floor."""
    r = half * rise
    off = r - half
    top = float(np.arctan2(np.sqrt(r * r - off * off), off))
    for side in (-1, 1):
        for i in range(count):
            a0, a1 = [(k / count) * (top - (.42 * band / r if key else 0)) + rng.normal(0, .010) for k in (i, i + 1)]
            pad = gap / 2 / r
            out = r + band * rng.uniform(.92, 1.14)
            f = x - proud + rng.uniform(-3, 3)
            corners = []
            for px in (f, f + deep):
                for (a, q) in ((a0 + pad, r), (a1 - pad, r), (a0 + pad, out), (a1 - pad, out)):
                    corners.append((px, y + side * (np.cos(a) * q - off), spring + np.sin(a) * q))
            hew(model, np.array(corners)[[0, 1, 2, 3, 4, 5, 6, 7]], stuff, rng, wonky=(0, .02, .02), order=order, **how)
        z = foot
        while jamb and z < spring - 1:
            h = min(rng.uniform(46, 74), spring - z)
            if spring - z - h < 28:
                h = spring - z
            w = band * rng.uniform(.95, 1.25)
            block(model, (x - proud + deep / 2 + rng.uniform(-2, 3), y + side * (half + w / 2), z + h / 2), (deep / 2, w / 2 - gap / 2, h / 2 - gap / 2), stuff, rng, order=order, **how)
            z += h
    if key:
        high = spring + crown(half, rise)
        b = band
        corners = [(px, y + s * w, high + zz) for px in (x - proud - 9, x + deep) for s in (-1, 1) for zz, w in ((-4, b * .30), (b * 1.35, b * .47))]
        hew(model, corners, keystuff or stuff, rng, wonky=(0, .01, .02), order=order, **{**how, 'chips': 0})


def column(model, rng, at, height, r=42., *, stuff, trim=None, drums=4, flutes=10, base=44., cap=46., band=None, broken=0., order=0., sides=30, back=False):
    """Three to five drums, a base and a capital half as wide again."""
    x, y, z = at
    trim = trim or stuff
    span = height - base - (0 if broken else cap)
    tone = stuff.draw(rng)
    for i in range(drums):
        a, b = base + span * i / drums, base + span * (i + 1) / drums
        w = [r * (1 - .10 * (k - base) / span) for k in (a, b)]
        cut = broken and i == drums - 1
        if cut:
            b = a + (b - a) * broken
        n = max(3, int((b - a) / 26))
        rows = [(w[0] - 7, a + 1, 0), (w[0] - 1, a + 5, 1), (w[0], a + 9, .35)]
        rows += [(w[0] + (w[1] - w[0]) * t, a + 14 + (b - a - 28) * t, 0) for t in np.linspace(0, 1, n)]
        rows += [(w[1], b - 9, .35), (w[1] - 1, b - 5, 1), (w[1] - 7, b - 1, 0)]
        if cut:
            rows += [(w[1] * .5, b + rng.uniform(-6, 8), 0), (0, b + 3, 0)]
        lathe(model, (x + rng.uniform(-1.5, 1.5), y + rng.uniform(-1.5, 1.5), z), rows, stuff, rng, sides=sides, flutes=flutes, deep=3.4, turned=rng.uniform(-.1, .1), order=order,
              tone=tone * rng.uniform(.9, 1.08), back=back, low=z + a - 20, high=z + b + 10)
    for k, (h, w, zz) in enumerate(((base * .55, r * 1.46, 0), (base * .45, r * 1.22, base * .55))):
        block(model, (x, y, z + zz + h / 2), (w, w, h / 2 - .8), trim, rng, order=order, wonky=(0, .01, .03), bevel=5, inset=0, hide=((1, 0, 0),))
    if not broken:
        for k, (h, w, zz) in enumerate(((cap * .40, r * 1.16, 0), (cap * .60, r * 1.55, cap * .40))):
            block(model, (x, y, z + height - cap + zz + h / 2), (w, w, h / 2 - .8), trim, rng, order=order, wonky=(0, .01, .03), bevel=5, inset=0, hide=((1, 0, 0),), taper=-.0)
    if band is not None:
        for zz in (base + 10, height - (cap if not broken else 60) - 14):
            w = r * (1 - .10 * (zz - base) / span) + 3.4
            lathe(model, at, [(w - 4, zz - 8, 0), (w, zz - 6, 1), (w + .6, zz - 2, .35), (w + .6, zz + 2, .35), (w, zz + 6, 1), (w - 4, zz + 8, 0)], band, rng, sides=sides, order=order, back=back)


def paving(model, rng, stuff, x0, x1, y0, y1, *, row=(74, 112), long=(1.0, 1.9), thick=15., gap=4.2, skip=None, top=0., step=2.2, order=0., far=None, **how):
    """Large slabs with small ones between, seen from the front and a little from above."""
    x = x0
    how.setdefault('hide', ((0, 0, -1), (1, 0, 0)))
    first = True

    def mend(x, y, d, w):
        """Where a large slab has no room, small stones do. Otherwise people stand over a hole."""
        for i, k in np.ndindex((2, 1) if d > w * 1.5 else (1, 2) if w > d * 1.5 else (2, 2)):
            e, v = (d / 2, w / 2) if d <= w * 1.5 and w <= d * 1.5 else (d / 2, w) if d > w else (d, w / 2)
            a, b = x + i * e, y + k * v
            if not skip(a + e / 2, b + v / 2, e / 2, v / 2):
                own = np.random.default_rng([int(abs(a) * 16), int(abs(b) * 16), int(b < 0)])
                z = top - thick * .8 - abs(own.normal(0, 1.4)) - 1
                block(model, (a + e / 2, b + v / 2, z), ((e - 3.4) / 2, (v - 3.4) / 2, thick * .8), stuff, own, spin=(own.normal(0, 1.6), own.normal(0, .8), own.normal(0, .8)), wonky=(.06, .06, 0), order=order,
                      low=z - thick * 3, high=z + thick, **how)
            elif min(e, v) > 24:
                mend(a, b, e, v)
    while x < x1 - 8:
        d = min(rng.uniform(*row), x1 - x)
        if x1 - x - d < row[0] * .5:
            d = x1 - x
        y = y0 - rng.uniform(0, d)
        while y < y1:
            w = d * (rng.uniform(*long) if rng.random() < .78 else rng.uniform(.45, .7))
            mid = (x + d / 2, y + w / 2)
            if not (skip and skip(*mid, d / 2, w / 2)):
                lift = -abs(rng.normal(0, step)) + (step if rng.random() < .12 else 0)
                z = top - thick + min(lift, 1.2)
                block(model, (*mid, z), ((d - gap) / 2, (w - gap) / 2, thick), stuff, rng, spin=(rng.normal(0, .6), rng.normal(0, .5), rng.normal(0, .5)), wonky=(.05, .05, 0), order=order,
                      low=z - thick * 3, high=z + thick, **how)
            elif skip:
                mend(x, y, d, w)
            y += w
        x += d
        first = False


def rubble(model, rng, stuff, at, spread, count, size=(8, 34), order=0., **how):
    """One large stone, a few middling and many small, at the foot of something."""
    for i in range(count):
        s = size[1] * (1 if i == 0 else rng.choice([.55, .4, .26, .2]) * rng.uniform(.8, 1.2))
        s = max(s, size[0] * .7)
        q = rng.normal(0, .45, 2) * spread
        rock(model, (at[0] + q[0], at[1] + q[1], at[2] + s * .34), s, stuff, rng, cuts=8 if i else 11, order=order, **how)

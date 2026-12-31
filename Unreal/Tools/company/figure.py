"""Gather cast parts into one skinned figure, paint it, and hand it to the exporter."""
from collections import defaultdict
from math import tau
import zlib

import numpy as np

from .forge import R, arr, carve, ramp

COOL = arr(.050, .055, .120)
WARM = arr(1.10, 1.02, .88)


def pigment(code):
    c = arr(*[(code >> s & 255) / 255 for s in (16, 8, 0)])
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4).astype(R)


class Stuff:
    """What a part is made of. `odd` is the neighbouring hue that breaks up the base."""
    def __init__(self, base, odd=None, rough=.8, metal=0., glow=0., sky=.0, wear=0., mottle=.10, scale=.06, deep=None, *, finish=None):
        self.finish = finish
        if finish is not None:
            rough, metal = finish.roughness, finish.metal
        self.base, self.odd = pigment(base), pigment(odd if odd is not None else base)
        self.rough, self.metal, self.glow, self.sky, self.wear = rough, metal, glow, sky, wear
        self.mottle, self.scale = mottle, scale
        self.deep = None if deep is None else pigment(deep)


def noise(p, seed=0):
    f = np.floor(p).astype(np.int64)
    u = p - f
    u = u * u * (3 - 2 * u)
    # Wrap lattice coordinates at 32 bits. Each of the eight corners
    # just adds the offset for the axes along which we took a step.
    dx, dy, dz = 374761393, 668265263, 2147483647
    base = (f[:, 0] * dx + f[:, 1] * dy + f[:, 2] * dz + seed * 97531).astype(np.uint32)
    out = np.zeros(len(p), np.float64)
    for z, wz in ((0, 1 - u[:, 2]), (dz, u[:, 2])):
        for y, wy in ((0, 1 - u[:, 1]), (dy, u[:, 1])):
            for x, wx in ((0, 1 - u[:, 0]), (dx, u[:, 0])):
                h = base + (x + y + z)
                h = (h ^ (h >> 13)) * 1274126177
                value = ((h ^ (h >> 16)) & 0xffff).astype(R) / 65535
                out += wx * wy * wz * value
    return (out * 2 - 1).astype(R)


def fbm(p, seed=0, n=3):
    return sum(noise(p * 2 ** i, seed + i) * .5 ** i for i in range(n)) / 1.75


def unfold(p, cut, up):
    """Thinning can fold a triangle over its neighbor, which shows as a dark notch. Slide its
    points between their neighbors, or turn an edge, wherever the worst triangle there gets
    better. `up` is where each point looked before."""
    p, cut = p.astype(np.float64), [[f[0], f[i], f[i + 1]] for f in cut for i in range(1, len(f) - 1)]
    rings = [set() for _ in p]
    for i, f in enumerate(cut):
        for a in f:
            rings[a].add(i)

    def lie(f):
        """1 for a face that looks where its points looked, -1 for one that is upside down."""
        # Avoid gathering an array of three rows for each triangle.
        i, j, k = f
        a = p[i]
        x, y, z = p[j] - a
        u, v, w = p[k] - a
        n = np.array((y * w - z * v, z * u - x * w, x * v - y * u))
        e = up[i] + up[j] + up[k]
        return float(n @ e) / max(1e-12, float(np.sqrt(n @ n) * np.sqrt(e @ e)))

    def slide(i):
        for a in cut[i]:
            ring, was = rings[a], p[a].copy()
            worst = min(lie(cut[j]) for j in ring)
            to = p[list({b for j in ring for b in cut[j]} - {a})].mean(0) - was
            to -= up[a] * float(to @ up[a])
            threshold = max(.3, worst)
            for much in (1, .5, .25):
                p[a] = was + to * much
                if all(lie(cut[j]) > threshold for j in ring):
                    return True
            p[a] = was
        return False

    def turn(i):
        for k in range(3):
            a, b, c = (cut[i][(k + j) % 3] for j in range(3))
            other = (rings[a] & rings[b]) - {i}
            if len(other) != 1:
                continue
            j = other.pop()
            d = next(x for x in cut[j] if x not in (a, b))
            new = [a, d, c], [d, b, c]
            if rings[c] & rings[d]:
                continue
            worst, before = min(map(lie, new)), lie(cut[i])
            if worst > max(before, -.5) and worst >= min(before, lie(cut[j])):
                cut[i], cut[j] = new
                rings[b].remove(i), rings[a].remove(j), rings[d].add(i), rings[c].add(j)
                return True
        return False

    for _ in range(4):
        F = np.array(cut)
        n, e = np.cross(p[F[:, 1]] - p[F[:, 0]], p[F[:, 2]] - p[F[:, 0]]), up[F].sum(1)
        turned = np.nonzero((n * e).sum(1) < .3 * np.linalg.norm(n, axis=1) * np.linalg.norm(e, axis=1))[0]
        if not any([lie(cut[i]) < .3 and (slide(i) or turn(i)) for i in turned]):
            break
    return p.astype(R), [tuple(f) for f in cut]


class Figure:
    def __init__(self, name):
        self.name, self.bones, self.parts = name, {}, []
        self.rich, self.fixed, self.shade, self.origin = {}, {}, {}, {}
        self.bone('Root', (0, 0, 0), (0, 0, 24), None)
        self.bone('Forward', (0, 100, 0), (0, 117, 0), 'Root')

    def bone(self, name, start, end, parent='Body'):
        assert name not in self.bones and (not parent or parent in self.bones), (name, parent)
        self.bones[name] = (np.asarray(start, float), np.asarray(end, float), parent)
        return name

    def add(self, v, faces, stuff, bind, tint=None, name=''):
        n = len(v)
        if callable(bind):
            bind = bind(v)
        elif isinstance(bind, str):
            bind = {bind: np.ones(n, R)}
        else:
            bind = {k: np.broadcast_to(np.asarray(w, R), (n,)) for k, w in bind.items()}
        total = sum(bind.values())
        assert name and all(name != p[0] for p in self.parts), f'{self.name}: a part needs a name of its own, not {name!r}'
        self.parts.append((name, v, faces, stuff, {k: w / total for k, w in bind.items()}, tint))

    def cast(self, shape, lo, hi, step, stuff, bind, tint=None, adapt=0., name=''):
        v, faces = carve(shape, lo, hi, step, adapt)
        self.add(v, faces, stuff, bind, tint, name)
        return v

    def thin(self, budget):
        """Spend the points where the shape bends. A face has a budget of its own (`fixed`), and
        `rich` gives other parts more or less than their share."""
        import bpy
        from mathutils.kdtree import KDTree

        def weight(name):
            return next((w for key, w in self.rich.items() if name.startswith(key)), 1.)
        fixed = {name: min(1., self.fixed[name] / len(v)) for name, v, *_ in self.parts if name in self.fixed}
        spent = sum(fixed[name] * len(v) for name, v, *_ in self.parts if name in fixed)
        share = (budget - spent) / max(1, sum(len(p[1]) * weight(p[0]) for p in self.parts if p[0] not in fixed))
        for i, (name, v, faces, stuff, bind, tint) in enumerate(self.parts):
            ratio = fixed[name] if name in fixed else share * weight(name)
            if ratio >= .98:
                continue
            data = bpy.data.meshes.new('thin')
            data.from_pydata(v.tolist(), [], faces, shade_flat=False)
            obj = bpy.data.objects.new('thin', data)
            bpy.context.scene.collection.objects.link(obj)
            mod = obj.modifiers.new('thin', 'DECIMATE')
            mod.ratio = ratio
            done = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            n = len(done.vertices)
            out = np.empty(n * 3, R)
            done.vertices.foreach_get('co', out)
            out = out.reshape(-1, 3)
            cut = [tuple(p.vertices) for p in done.polygons]
            # Weights and paint come from the nearest point that was there before.
            tree = KDTree(len(v))
            for j, p in enumerate(v.tolist()):
                tree.insert(p, j)
            tree.balance()
            near = np.array([tree.find(p)[1] for p in out.tolist()])
            up = np.empty(len(v) * 3, R)
            data.vertices.foreach_get('normal', up)
            out, cut = unfold(out, cut, up.reshape(-1, 3)[near])
            at = self.origin.get(name)
            self.origin[name] = near if at is None else at[near]
            self.parts[i] = (name, out, cut, stuff, {b: w[near] for b, w in bind.items()}, tint)
            bpy.data.objects.remove(obj)
            bpy.data.meshes.remove(data)

    def paint(self, mesh, fast=False):
        """Colors, roughness, metal, light and specular for every point."""
        count = len(mesh.vertices)
        P, N = np.empty(count * 3, R), np.empty(count * 3, R)
        mesh.vertices.foreach_get('co', P), mesh.vertices.foreach_get('normal', N)
        P, N = P.reshape(-1, 3), N.reshape(-1, 3)
        E = np.empty(len(mesh.edges) * 2, np.int32)
        mesh.edges.foreach_get('vertices', E)
        a, b = np.concatenate((E.reshape(-1, 2), E.reshape(-1, 2)[:, ::-1])).T
        degree = np.maximum(1, np.bincount(a, minlength=count))

        def near(x):
            return np.bincount(a, weights=x[b], minlength=count) / degree

        chord = P[a] - P[b]
        bend = (chord * N[a]).sum(1) / np.maximum(.02, np.linalg.norm(chord, axis=1))
        bend = np.bincount(a, weights=bend, minlength=count) / degree
        bend = .5 * bend + .5 * near(bend)
        # Every grade and person in the same gear stands in the same shadows.
        key = tuple(p[0] for p in self.worn)
        if key not in self.shade:
            far, close = shadows(mesh, P, N, 10 if fast else 26)
            for _ in range(2):
                far, close = far * .6 + near(far) * .4, close * .6 + near(close) * .4
            self.shade[key] = far, close
        far, close = self.shade[key]
        rgb, coat = np.empty((count, 3), R), np.empty((count, 4), R)
        at = 0
        for name, v, _, stuff, _, tint in self.worn:
            s = slice(at, at + len(v))
            at += len(v)
            p, n, k = P[s], N[s], bend[s]
            f, c = far[s], close[s]
            q = v.astype(R)
            seed = zlib.crc32(name.encode()) & 0xfff
            blot = fbm(q * stuff.scale, seed)
            fine = fbm(q * stuff.scale * 5, seed + 7)
            hue = np.clip(.38 + blot * 1.5, 0, 1)[:, None]
            col = stuff.base * (1 - hue) + stuff.odd * hue
            rough, metal, glow = np.full(len(v), stuff.rough, R), np.full(len(v), stuff.metal, R), np.full(len(v), stuff.glow, R)
            if tint is not None:
                got = tint(q, n, col, dict(blot=blot, fine=fine, bend=k, far=f, close=c, at=self.origin.get(name, np.arange(len(v)))))
                col, extra = got if isinstance(got, tuple) else (got, {})
                rough, metal, glow = (np.broadcast_to(extra.get(x, y), (len(v),)).astype(R) for x, y in (('rough', rough), ('metal', metal), ('glow', glow)))
            col = col * (1 + stuff.mottle * (.7 * blot + .5 * fine))[:, None]
            up = n[:, 2]
            # A painter puts the sky into steel by hand: a light crown, a dark
            # horizon and a warm bounce from the ground.
            sky = stuff.sky
            if sky:
                g = .92 + .42 * ramp(.05, .95, up) - .34 * np.exp(-((up + .12) / .26) ** 2) + .12 * ramp(-.3, -.9, up)
                col = col * (1 + sky * (g - 1))[:, None]
                col = col * (1 + sky * ramp(-.15, -.9, up)[:, None] * arr(.26, .06, -.18))
            else:
                col = col * (.93 + .16 * up)[:, None]
            keep = 1 - .85 * np.clip(glow, 0, 1)
            edge = np.clip((k - .035) * 3.2, 0, 1) * keep
            pit = np.clip((-k - .03) * 2.6, 0, 1) * keep
            shine = .30 + .55 * metal
            col = col * (1 + shine * edge * (1 - .7 * f))[:, None] + (edge * metal * .055)[:, None] * arr(1., .93, .8)
            dark = np.clip(.80 * f * (1.7 - .7 * f) + .52 * c + .38 * pit, 0, .93) * keep
            deep = col * arr(.30, .25, .33) + COOL * .10 if stuff.deep is None else np.broadcast_to(stuff.deep, col.shape)
            col = col * (1 - dark)[:, None] + deep * dark[:, None]
            # The eye should climb to the face, so the ground keeps some of the light.
            lift = .80 + .24 * ramp(10, 165, p[:, 2])
            col = col * (1 - keep + keep * lift)[:, None]
            rgb[s] = np.clip(col, .003, 1.)
            rough = np.clip(rough + .10 * f - .10 * edge * metal + .07 * fine, .22, .97)
            coat[s] = np.stack([rough, metal, glow, .12 + .23 * metal], -1)
        return rgb, coat

    def mesh(self, fast=False, without=()):
        """`without` names the parts, by how they begin, that a lower grade has not earned."""
        import bpy
        self.worn = [p for p in self.parts if not p[0].startswith(tuple(without))]
        P, faces, at = [], [], 0
        for _, v, f, *_ in self.worn:
            # Turn from facing +Y to facing -X.
            P.append(np.stack([-v[:, 1], v[:, 0], v[:, 2]], -1))
            faces.extend(tuple(i + at for i in q) for q in f)
            at += len(v)
        data = bpy.data.meshes.new(self.name)
        P = np.vstack(P)
        data.from_pydata(P.tolist(), [], faces)
        data.validate()
        data.polygons.foreach_set('use_smooth', [True] * len(data.polygons))
        data.update()
        rgb, coat = self.paint(data, fast)
        colors = data.color_attributes.new(name='Dye', type='FLOAT_COLOR', domain='POINT')
        data.color_attributes.active_color = colors
        colors.data.foreach_set('color', np.column_stack([rgb, np.ones(len(rgb), R)]).ravel())
        loops = np.empty(len(data.loops), np.int32)
        data.loops.foreach_get('vertex_index', loops)
        for label, uv in (('Finish', (coat[:, 0], 1 - coat[:, 1])), ('Light', (coat[:, 2], 1 - coat[:, 3])),
                          ('LocalXY', (P[:, 1], 1 - P[:, 0])), ('LocalZ', (P[:, 2], np.full(len(P), .31, R)))):
            data.uv_layers.new(name=label).data.foreach_set('uv', np.stack(uv, -1)[loops].astype(R).ravel())
        mesh = bpy.data.objects.new(self.name, data)
        weights, at = defaultdict(list), 0
        for _, v, _, _, bind, _ in self.worn:
            for bone, w in bind.items():
                assert bone in self.bones, bone
                step = np.round(w * 50).astype(int)
                for level in np.unique(step):
                    if level:
                        weights[bone, level / 50].append(at + np.flatnonzero(step == level))
            at += len(v)
        groups = {bone: mesh.vertex_groups.new(name=bone) for bone in self.bones}
        for (bone, w), hits in weights.items():
            groups[bone].add(np.concatenate(hits).tolist(), w, 'REPLACE')
        return mesh

    def rig(self, mesh, collection):
        import bpy
        collection.objects.link(mesh)
        skeleton = bpy.data.armatures.new(self.name + ' bones')
        rig = bpy.data.objects.new('Armature', skeleton)
        collection.objects.link(rig)
        bpy.ops.object.select_all(action='DESELECT')
        bpy.context.view_layer.objects.active = rig
        rig.select_set(True)
        bpy.ops.object.mode_set(mode='EDIT')
        for key, (a, b, parent) in self.bones.items():
            bone = skeleton.edit_bones.new(key)
            bone.head, bone.tail = (-a[1], a[0], a[2]), (-b[1], b[0], b[2])
            if parent:
                bone.parent = skeleton.edit_bones[parent]
        bpy.ops.object.mode_set(mode='OBJECT')
        mesh.parent = rig
        mesh.modifiers.new('Skin', 'ARMATURE').object = rig
        return rig

    def export(self, folder, mesh, rig):
        import bpy
        bpy.ops.object.select_all(action='DESELECT')
        mesh.select_set(True), rig.select_set(True)
        bpy.context.view_layer.objects.active = rig
        bpy.ops.export_scene.fbx(filepath=str(folder / (self.name + '.fbx')), use_selection=True,
                                 object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, bake_anim=False,
                                 mesh_smooth_type='FACE', apply_unit_scale=True, colors_type='LINEAR', axis_forward='-Y', axis_up='Z')


def shadows(mesh, P, N, count):
    """How closed in each point is, at arm's length and within a finger's width."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    tree = BVHTree.FromPolygons([tuple(p) for p in P.tolist()], [q.vertices[:] for q in mesh.polygons])
    j = np.arange(count) + .5
    r, t = np.sqrt(j / count), j * tau * .618033988749895
    rays = np.stack([r * np.cos(t), r * np.sin(t), np.sqrt(1 - r * r)], -1)
    side = np.where(np.abs(N[:, 2:3]) < .9, arr(0, 0, 1), arr(1, 0, 0))
    u = np.cross(side, N)
    u /= np.maximum(1e-6, np.linalg.norm(u, axis=1, keepdims=True))
    w = np.cross(N, u)
    far, close = np.zeros(len(P), R), np.zeros(len(P), R)
    start = P + N * .12
    cast = tree.ray_cast
    starts = [Vector(p) for p in start.tolist()]
    for ray in rays:
        d = u * ray[0] + w * ray[1] + N * ray[2]
        hit = np.array([h if (h := cast(p, Vector(q), 30.)[3]) is not None else 99. for p, q in zip(starts, d.tolist())], R)
        far += np.clip(1 - hit / 30, 0, 1) ** 1.6
        close += np.clip(1 - hit / 3, 0, 1)
    return far / count, close / count

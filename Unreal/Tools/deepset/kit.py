"""The Deep's workshop: shape in distances, paint by form, light in Cycles.

Everything is in centimeters in the game's own axes. +X goes into the picture,
+Y to the right and +Z up. Blender sees Y mirrored, which Unreal undoes when it
imports the file.
"""
from copy import copy

import numpy as np

from . import noise
from .sdf import Clay, box, capsule, smin, spin

__all__ = ["Clay", "Model", "Paint", "Lamp", "box", "capsule", "smin", "spin", "noise", "linear", "mix", "ramp"]


def linear(color):
    """0xRRGGBB as linear light."""
    if not isinstance(color, (int, np.integer)):
        return np.asarray(color, np.float32)
    c = np.array([(color >> 16) & 255, (color >> 8) & 255, color & 255], np.float32) / 255
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4).astype(np.float32)


def mix(a, b, t):
    t = np.asarray(t, np.float32)
    return a + (b - a) * (t[..., None] if t.ndim and np.ndim(a) > t.ndim - 1 else t)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def ramp(stops, t):
    """Blend through (dark, middle, light), each with its own hue."""
    colors = np.stack([linear(c) for c in stops])
    x = np.clip(t, 0, 1) * (len(colors) - 1)
    i = np.minimum(x.astype(int), len(colors) - 2)
    return colors[i] + (colors[i + 1] - colors[i]) * (x - i)[:, None]


def surface(rough, metal, spec, finish, polished=None):
    """Resolve the same four channels for sculpted, cut and sheet geometry."""
    if finish is not None:
        return finish.roughness if polished is None else polished, finish.metal, -finish.width, finish.selector
    if spec is None:
        spec = float(np.interp(rough, [.38, .88], [.47, .12]))
    return rough, metal, spec, -1


class Surface:
    def finished(self, finish):
        """Use a different substrate with this dye, keeping the shared palette intact."""
        other = copy(self)
        other.finish = finish
        other.rough, other.metal, other.spec, other.selector = surface(self.rough, self.metal, self.spec, finish)
        return other


class Paint(Surface):
    """How one kind of matter takes light, wear and color."""
    def __init__(self, dark, middle, light, rough=.86, metal=0., spec=None, wear=1., glow=.0, jitter=.11, edge=.5, ember=0.,
                 grain=.012, dust=None, dusty=0., *, finish=None, polished=None):
        self.stops = (dark, middle, light)
        self.finish = finish
        self.rough, self.metal, self.spec, self.selector = surface(rough, metal, spec, finish, polished)
        self.wear, self.glow = wear, glow
        self.jitter, self.edge, self.ember, self.grain = jitter, edge, ember, grain
        self.dust, self.dusty = dust, dusty


class Lamp:
    """A light of the game. It travels as a socket of the hall, and its name says what it is.

    `power` is in ten thousand watts over centimeters. `size` is the radius that
    makes the shadow soft. A beam spreads by `shape` (whole angle, soft part), a
    pane is a window of `shape` centimeters: deep, wide. `shadow` is off for soft fill.
    `role` is L for a lamp, F for a flame, K for the key, W for a window, A for the
    light on the star of a hall, and C for a core. G is no lamp but the hidden card
    in front, with the strength of its glow and its paint in thousandths.
    """
    KINDS = dict(POINT='Lamp', SPOT='Beam', AREA='Pane')

    def __init__(self, at, color, power, size=20., kind='POINT', aim=None, shape=None, shadow=True, role='L'):
        self.at, self.color, self.power, self.size, self.role = at, color, power, size, role
        self.kind, self.aim, self.shape, self.shadow = kind, aim, shape, shadow

    def label(self, index):
        way = np.asarray(self.aim if self.aim is not None else (1, 0, 0), np.float64)
        way = way / np.linalg.norm(way) * 100
        wide = self.shape or (0, 0)
        wide = (np.degrees(wide[0]), wide[1] * 100) if self.kind == 'SPOT' else wide
        numbers = [self.power * (1000 if self.role == 'G' else 10), self.size, *way, *wide, self.shadow]
        return '_'.join([f'SOCKET_{self.role}', self.KINDS[self.kind], f'{index}', f'{self.color:06x}'] + [f'{round(v)}'.replace('-', 'm') for v in numbers])


class Model:
    """Finished parts with everything that a vertex carries into the game."""
    FIELDS = dict(point=3, normal=3, dye=3, rough=1, metal=1, glow=1, spec=1, wear=1, ember=1, order=1, selector=1)

    def __init__(self, name):
        self.name = name
        self.parts = {k: [] for k in self.FIELDS}
        self.tris, self.quads, self.count = [], [], 0
        self.seams = {}

    def join(self, tris, quads, *, finish=None, polished=None, **fields):
        if finish is not None:
            fields['rough'], fields['metal'], fields['spec'], fields['selector'] = surface(None, None, None, finish, polished)
        n = len(fields['point'])
        for key, wide in self.FIELDS.items():
            v = fields.get(key, -1. if key == 'selector' else 0.)
            v = np.asarray(v, np.float32)
            v = np.broadcast_to(v, (n, wide) if wide > 1 else (n,)) if v.ndim < (2 if wide > 1 else 1) or v.shape[0] != n else v
            self.parts[key].append(np.array(v, np.float32))
        self.tris.append(np.asarray(tris, np.int64).reshape(-1, 3) + self.count)
        self.quads.append(np.asarray(quads, np.int64).reshape(-1, 4) + self.count)
        self.count += n

    def field(self, key):
        return np.concatenate(self.parts[key]) if self.parts[key] else np.zeros((0, 3))

    def clay(self, clay, paints, *, tone=None, shade=None, adaptivity=0., keep=None, order=0., sun=(-.45, -.35, .82), hollow=None,
             finishes=None, paint_ids=None):
        """Mesh a sculpture and paint it by its form.

        Part numbers hold the paint in thousands and the piece in the rest.
        """
        p, tris, quads = clay.surface(adaptivity)
        if not len(p):
            return
        if keep is not None:
            ok = keep(p)
            index = np.cumsum(ok) - 1
            tris = index[tris[ok[tris].all(1)]]
            quads = index[quads[ok[quads].all(1)]]
            p = p[ok]
        h = clay.voxel
        n = clay.normal(p, .9 * h)
        soft = clay.normal(p, 2.6 * h)
        owner = clay.owner(p - .35 * h * n).astype(np.int64)
        part = owner.copy()
        for tagged, original in (paint_ids or {}).items():
            part[owner == tagged] = original
        # Edges stand clear of their surroundings, joints are enclosed by them.
        near = clay.sample(p + 1.6 * h * n) / (1.6 * h)
        wide = clay.sample(p + 5 * h * soft) / (5 * h)
        inner = -clay.sample(p - 2.2 * h * soft) / (2.2 * h)
        edge = step(.12, .62, 1 - inner) * step(.72, .98, near)
        cavity = 1 - step(.25, .95, .45 * near + .55 * wide)
        sun = np.asarray(sun, np.float32) / np.linalg.norm(sun)
        dye = np.zeros((len(p), 3), np.float32)
        values = {k: np.zeros(len(p), np.float32) for k in ('rough', 'metal', 'glow', 'spec', 'wear', 'ember', 'selector')}
        blot = noise.fbm(p * .011, 3, 7)
        fine = noise.fbm(p * .05, 2, 19)
        for number in np.unique(part // 1000):
            paint = paints[number]
            at = part // 1000 == number
            piece = noise._hash(part[at], part[at] * 0, part[at] * 0, 91).astype(np.float32) / 4294967296.
            hue = noise._hash(part[at], part[at] * 0, part[at] * 0, 173).astype(np.float32) / 4294967296.
            t = .46 + .24 * (soft[at] @ sun) + .13 * blot[at] + .06 * fine[at] + paint.jitter * 2 * (piece - .5) * 1.6
            t = t + paint.edge * edge[at] - .42 * cavity[at]
            c = ramp(paint.stops, t)
            c = c * (1 + .10 * (hue - .5)[:, None] * np.array([1.6, .2, -1.6], np.float32))
            if paint.dust is not None:
                lie = step(.45, .9, n[at][:, 2]) * step(-.25, .45, blot[at] + .5 * fine[at] + paint.dusty)
                lie = np.maximum(lie, .8 * cavity[at] * step(.0, .5, n[at][:, 2]))
                c = mix(c, linear(paint.dust) * (.8 + .5 * fine[at])[:, None], .72 * lie)
            dye[at] = c
            values['rough'][at] = paint.rough
            values['spec'][at] = paint.spec
            for key in ('metal', 'glow', 'wear', 'ember', 'selector'):
                values[key][at] = getattr(paint, key)
        if shade is not None:
            dye = shade(p, n, dye, part, edge, cavity)
        for tagged, finish in (finishes or {}).items():
            at = owner == tagged
            values['rough'][at] = finish.roughness
            values['metal'][at] = finish.metal
            values['spec'][at] = -finish.width
            values['selector'][at] = finish.selector
        if len(p) and (np.ptp(values['selector']) or np.ptp(values['spec'])):
            self._clay_seams(clay, p, (tris, quads), owner, values, edge)
        values['rough'] = np.clip(values['rough'] - .10 * edge, .2, .98)
        self.join(tris, quads, point=p, normal=mix(n, soft, .25), dye=np.clip(dye, .0015, 1), order=order, **values)
        return p

    def _clay_seams(self, clay, p, faces, owner, values, edge):
        """Choose one finish per boundary polygon. Keep the original points for AO and room division."""
        for group in faces:
            roles, repeat = values['selector'][group], values['spec'][group]
            mixed = (np.ptp(roles, axis=1) != 0) | ((roles[:, 0] >= 0) & (np.ptp(repeat, axis=1) != 0))
            cuts = group[mixed]
            if not len(cuts):
                continue
            center = p[cuts].mean(axis=1)
            h = clay.voxel
            inside = clay.owner(center - .35 * h * clay.normal(center, .9 * h))
            for face, middle, tag in zip(cuts, center, inside):
                # Majority by surface, ignoring piece numbers. Resolve ties
                # from the field just inside the face, then the nearest corner.
                keys = [(values['selector'][i], values['spec'][i]) for i in face]
                distance = np.sum((p[face] - middle) ** 2, axis=1)
                k = max(range(len(face)), key=lambda j: (keys.count(keys[j]), owner[face[j]] == tag, -distance[j]))
                i = face[k]
                base = values['rough'][i]
                self.seams[tuple(face + self.count)] = (np.clip(base - .10 * edge[face], .2, .98),
                                                       values['metal'][i], *keys[k])

    def merge(self, other, move=None):
        fields = {k: other.field(k) for k in self.FIELDS}
        if move is not None:
            fields['point'], fields['normal'] = move(fields['point'], fields['normal'])
        for face, profile in other.seams.items():
            self.seams[tuple(i + self.count for i in face)] = profile
        self.join(np.concatenate(other.tris), np.concatenate(other.quads), **fields)

    def divide(self, rooms):
        """Cut a hall into the given rooms: names, and a function from the middle of every loose piece to a room.

        Lumen keeps one distance field and a few cards for each mesh. A hall in
        one mesh would get cells of twenty centimeters. No stone is ever cut.
        """
        names, choose = rooms
        point = self.field('point')
        tris, quads = np.concatenate(self.tris), np.concatenate(self.quads)
        # The bevels of a stone have vertices of their own, so join what shares a place.
        _, place = np.unique(np.round(point * 4).astype(np.int64), axis=0, return_inverse=True)
        place = place.ravel()
        edges = np.concatenate([place[tris[:, [0, 1]]], place[tris[:, [1, 2]]], place[quads[:, [0, 1]]], place[quads[:, [1, 2]]], place[quads[:, [2, 3]]]])
        label = np.arange(place.max() + 1)
        while True:
            low = np.minimum(label[edges[:, 0]], label[edges[:, 1]])
            fresh = label.copy()
            np.minimum.at(fresh, edges[:, 0], low)
            np.minimum.at(fresh, edges[:, 1], low)
            np.minimum.at(fresh, label, fresh)
            fresh = fresh[fresh]
            if (fresh == label).all():
                break
            label = fresh
        _, piece = np.unique(label[place], return_inverse=True)
        size = np.bincount(piece)
        middle = np.column_stack([np.bincount(piece, point[:, i]) / size for i in range(3)])
        room = choose(middle)[piece]
        out = []
        for number, name in enumerate(names):
            keep = room == number
            index = np.cumsum(keep) - 1
            part = Model(self.name + name)
            for face, profile in self.seams.items():
                if keep[face[0]]:
                    part.seams[tuple(index[i] for i in face)] = profile
            part.join(index[tris[keep[tris[:, 0]]]], index[quads[keep[quads[:, 0]]]], **{k: self.field(k)[keep] for k in self.FIELDS})
            out.append(part)
        return out

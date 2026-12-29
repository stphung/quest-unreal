"""Fitting surface from Rowan's collar to his wrists and soles.

Keep the forearms the player sees. Weld their crooks to the upper arms in
an open stance, carrying the paint and bone weights through the join.
"""
from collections import Counter, defaultdict
from dataclasses import dataclass

import numpy as np

from .. import road
from ..anatomy import SIDE
from ..forge import norm, ramp, volume
from ..road import ARM, BICEP, TWIST
from .rowan_finish import finish, taper
from .rowan_form import bell, form, measures, posed, roll_bones, roll_frames, roll_weights, soften, triangles


def clip(p, tri, table, distance):
    """Keep the positive half, with a single intersection per crossed edge."""
    keep = distance > 0
    ids = keep.cumsum() - 1
    count = keep.sum()
    inside = keep[tri].sum(1)
    result = ids[tri[inside == 3]].tolist()
    edges = {}
    for face in tri[(inside > 0) & (inside < 3)]:
        corners = []
        for a, b in zip(face, np.roll(face, -1)):
            if keep[a]:
                corners.append(ids[a])
            if keep[a] != keep[b]:
                key = min(a, b), max(a, b)
                corners.append(edges.setdefault(key, count + len(edges)))
        result.extend((corners[0], x, y) for x, y in zip(corners[1:-1], corners[2:]))
    i, j = np.array(list(edges)).T
    t = (distance[i] / (distance[i] - distance[j]))[:, None]

    def cut(q):
        return np.vstack([q[keep], q[i] * (1. - t) + q[j] * t])

    return cut(p), np.array(result, np.int32), cut(table)


def rims(faces):
    """Follow the two open loops around the elbows."""
    count = Counter()
    for a, b, c in faces:
        for i, j in ((a, b), (b, c), (c, a)):
            count[min(i, j), max(i, j)] += 1
    ends = defaultdict(list)
    for (i, j), n in count.items():
        if n == 1:
            ends[i].append(j)
            ends[j].append(i)
        elif n != 2:
            raise ValueError('Non-manifold edge on Rowan')
    loops = []
    while ends:
        path = [min(ends)]
        while True:
            a, b = ends.pop(path[-1])
            step = b if len(path) > 1 and a == path[-2] else a
            if step == path[0]:
                break
            path.append(step)
        loops.append(np.array(path))
    return loops


def ring(p, ids, pivot, axis):
    x = norm(np.cross((0, 1, 0), axis))
    y = norm(np.cross(axis, x))
    q = p[ids] - pivot
    angles = np.unwrap(np.arctan2(q @ y, q @ x))
    if angles[-1] < angles[0]:
        angles, ids = angles[::-1], ids[::-1]
    start = np.argmin(angles % (2 * np.pi))
    a = np.unwrap(np.roll(angles, -start) % (2 * np.pi))
    # Keep the order around a small overhang in the crook.
    step = np.arange(len(a)) * 1.e-5
    return np.roll(ids, -start), np.maximum.accumulate(a - step) + step


def sample(path, angle, p, weights):
    ids, a = path
    j = np.searchsorted(a, angle, side='right') % len(ids)
    low = a[j - 1] - (2 * np.pi) * ((j == 0) & (angle < a[0]))
    high = a[j] + (2 * np.pi) * ((j == 0) & (angle >= a[-1]))
    t = ((angle - low) / (high - low))[:, None]
    return tuple(col[ids[j - 1]] * (1. - t) + col[ids[j]] * t for col in (p, weights))


def bridge(first, last):
    """Stitch rings of different density in order around the elbow."""
    a, low = first
    b, high = last
    i = j = 0
    result = []
    while i < len(a) or j < len(b):
        start, end = a[i - 1], b[j - 1]
        if j >= len(b) or (i < len(a) and low[i] <= high[j]):
            result.append((start, end, a[i]))
            i += 1
        else:
            result.append((start, end, b[j]))
            j += 1
    return np.array(result, np.int32)


def navel(p, faces, table):
    """A small oblique dimple just above the waist. Refine only the nearby
    triangles and share each new edge vertex with its neighbor."""
    level = 142.3
    for radius in (4.5, 3.4, 2.):
        x, y, z = p.T
        near = (x * x + (z - level) ** 2 < radius ** 2) & (y > 8.)
        face = faces[near[faces].any(1)]
        edges = np.vstack([face[:, [i, (i + 1) % 3]] for i in range(3)])
        edges = np.unique(np.sort(edges, axis=1), axis=0)
        edges = edges[np.linalg.norm(p[edges[:, 0]] - p[edges[:, 1]], axis=1) > .25]
        if not len(edges):
            break
        midpoint = {tuple(edge): len(p) + k for k, edge in enumerate(edges)}
        p = np.vstack([p, p[edges].mean(1)])
        table = np.vstack([table, table[edges].mean(1)])

        def mid(a, b):
            return midpoint.get((min(a, b), max(a, b)))

        def split(a, b, c):
            i, j, k = mid(a, b), mid(b, c), mid(c, a)
            if i is None and j is None and k is None:
                return [(a, b, c)]
            if i is None:
                return split(b, c, a)
            if j is None and k is None:
                return [(a, i, c), (i, b, c)]
            if j is None:
                return split(c, a, b)
            if k is None:
                return [(a, i, c), (i, b, j), (i, j, c)]
            return [(a, i, k), (b, j, i), (c, k, j), (i, j, k)]

        some = np.isin(faces, edges).sum(1) >= 2
        fine = np.array([f for a, b, c in faces[some] for f in split(a, b, c)], np.int32)
        faces = np.vstack([faces[~some], fine])
    x, y, z = p.T
    u = z - level + .16 * x
    p[:, 1] += ramp(8., 12., y) * (-.72 * bell(x, .03, .68) * bell(u, .02, 1.) +
                                   .154 * bell(x, 0., 1.08) * bell(u, .91, .51) +
                                   .065 * bell(x, 0., .87) * bell(u, -.47, .24))
    return p, faces, table


def wrist(body, side, p, faces, color):
    """End the forearm on the rounded section used by the movable bare hand."""
    s = body.s
    twist, fore = TWIST[side], ARM[side][1]
    # Preserve the taper and the two ends. The same contour serves the
    # fitting surface, rolled sleeves, hand wraps and bare forearm.
    axis = s.to[twist] - s.to[fore]
    span = np.linalg.norm(axis)
    start = p - s.to[fore]
    along = start @ axis / span
    radial = start - np.outer(along, axis / span)
    thick = ramp(-1., 7., along) * ramp(span - 4.8, span - 9., along) * ramp(11., 8., np.linalg.norm(radial, axis=1))
    # Carry the outside of the elbow onto the high belly. The two arms
    # fold in different directions in the guard. Ease the fuller side
    # there, then give both the same taper and leave the wrist untouched.
    shaft = ramp(-12., 0., along) * ramp(span - 4.7, span - 10., along) * ramp(14., 8., np.linalg.norm(radial, axis=1))
    elbow = (.62 - .21 * side) * bell(along, 1., 6.4)
    belly = .94 * bell(along, 7.55, 6.7) + .21 * bell(along, 21.4, 5.5)
    swell = .83 * thick * (.23 + .53 * bell(along, 19., 9.)) + shaft * (elbow + belly)
    p = p + swell[:, None] * road.unit(radial)
    # Local X faces the back of the hand, Y follows the fingers, Z the thumb.
    straight = s.turn[twist] @ road.between(s.at[twist] - s.at[fore], (0., 1., 0.)).T
    frame = straight * (side, 1., 1.)
    q = (p - s.to[twist]) @ frame
    x, y, z = q.T
    length = 24.
    size = length * (1. + .05 * ramp(0., -.3 * length, y))
    # Base and radius of the round corners of Hand::Flesh. Draw the last
    # ring below the overlap so the cut edge can never catch a highlight.
    offset = np.maximum(abs(q[:, (0, 2)]) - size[:, None] * (.0125, .057), 0.)
    r = np.linalg.norm(offset, axis=1)
    along = offset * np.sign(q[:, (0, 2)]) / np.maximum(r[:, None], 1.e-9)
    facing = along @ frame[:, (0, 2)].T
    blend = ramp(-5.8, -2.35, y) * ramp(.32, 1.8, r)
    change = (.098 * size - r - .405 * ramp(-2., -.55, y)) * blend
    p = p + facing * change[:, None]
    n = road.normals(p, faces)
    turn = np.arctan2(z, x)
    value = .96 + .12 * np.sin(turn) + .04 * np.cos(turn)
    paint = road.pigment(body.size['skin'][0][0])[:3] * value[:, None]
    return p, n, color + (paint - color) * ramp(-7., -3.1, y)[:, None]


def forearms(body, opened, names):
    """The player's actual forearms, including the special binding of each elbow."""
    mask = np.char.startswith(names, 'hand')
    tri = triangles(body.faces)
    ids = (mask.cumsum() - 1)[tri[mask[tri].all(1)]]
    # Cast with the same rotation stops as the visible forearm. Keep the
    # original pair of weights for joining and smoothing the elbow seam.
    roll_frames(body.s)
    weights = dict(zip(body.bones, body.table[mask].T))
    rolled = weights.copy()
    roll_weights(rolled)
    arms = np.zeros_like(body.guard[mask])
    dye = body.dye.copy()
    for side, tag in SIDE.items():
        mine = names == 'hand' + tag
        first = np.flatnonzero(mine)[0]
        faces = [tuple(i - first for i in f[::-1]) for f in body.faces if mine[f[0]]]
        p = road.forearm(body.guard[mine], faces, body.s.to[ARM[side][1]], body.s.to[TWIST[side]])
        p, n, dye[mine] = wrist(body, side, p, faces, dye[mine])
        which = mine[mask]
        arms[which], _ = body.rest(p, n, {k: v[which] for k, v in rolled.items()}, side)
    return posed(opened, arms, rolled), ids, weights, dye[mask]


def elbow_cut(s, data, bones, upper):
    p, faces, weights, colors = data
    # Stitch in the mirrored winding of the finished hero.
    if volume(p, faces) > 0:
        faces = faces[:, ::-1]
    distance = np.ones(len(p))
    for side, (arm, fore, _) in ARM.items():
        center = s.to[fore]
        axis = norm(center - s.to[arm])
        influence = sum(weights.get(b, 0.) for b in (arm, BICEP[side], fore, TWIST[side]))
        use = (influence > .75) & (p[:, 0] * side > 26.4)
        along = (p[use] - center) @ axis
        distance[use] = -along - 9.2 if upper else along + 2.9
    cols = [weights.get(bone, np.zeros(len(p))) for bone in bones]
    table = np.column_stack([*cols, colors, np.full(len(p), float(not upper))])
    q, f, w = clip(p, faces, table, distance)
    paths = rims(f)
    if len(paths) != 2:
        raise ValueError('Expected one opening at each of Rowan’s elbows')
    return q, f, w, paths


def join(s, high, low):
    bones = sorted(set(high[2]) | set(low[2]))
    top = elbow_cut(s, high, bones, True)
    bottom = elbow_cut(s, low, bones, False)
    first = len(top[0])
    p = np.vstack([top[0], bottom[0]])
    table = np.vstack([top[2], bottom[2]])
    faces = [top[1], bottom[1] + first]
    for side, (arm, fore, _) in ARM.items():
        center = s.to[fore]
        axis = norm(center - s.to[arm])

        def path(part, offset):
            loop = max(part[3], key=lambda ids: part[0][ids, 0].mean() * side)
            return ring(p, loop + offset, center, axis)

        upper, lower = path(top, 0), path(bottom, first)
        last = upper
        for i in range(1, 8):
            # Stagger alternate rings, so no edge runs straight down the join.
            angle = np.linspace(0., 2 * np.pi, 54, endpoint=False) + .04 * (i % 2)
            here = np.arange(len(angle)) + len(p), angle
            a, wa = sample(upper, angle, p, table)
            b, wb = sample(lower, angle, p, table)
            t = i / 8.
            p = np.vstack([p, a * (1. - t) + b * t])
            table = np.vstack([table, wa * (1. - t) + wb * t])
            faces.append(bridge(last, here))
            last = here
        faces.append(bridge(last, lower))

    tri = np.vstack(faces)
    # Share the skin and roll weights across the elbow. Do not dilute the
    # detailed forearm or the wrist ring the moving hand is fitted to.
    blend = np.zeros(len(p))
    for arm, fore, _ in ARM.values():
        axis = norm(s.to[fore] - s.to[arm])
        d = p - s.to[fore]
        along = d @ axis
        r = np.linalg.norm(d - np.outer(along, axis), axis=1)
        blend += ramp(14., 10., r) * ramp(-14., -9., along) * ramp(1.8, -3., along)
    p = soften(p, tri, blend * .57, 7)
    i, j = tri.ravel(), tri[:, [1, 2, 0]].ravel()
    count = np.bincount(i, minlength=len(p))
    for _ in range(6):
        mean = np.stack([np.bincount(i, col[j], minlength=len(p)) for col in table.T], 1)
        table += blend[:, None] * .7 * (mean / np.maximum(count[:, None], 1) - table)
    p, tri, table = navel(p, tri, table)
    if rims(tri) or len(p) - len(tri) // 2 != 2:
        raise ValueError('The fitting surface must close at the elbows and soles')
    bind = table[:, :len(bones)]
    bind /= bind.sum(1, keepdims=True)
    return p, tri[:, ::-1], dict(zip(bones, bind.T)), table[:, -4:-1], table[:, -1]


@dataclass
class Surface:
    open: object
    points: np.ndarray
    faces: np.ndarray
    weights: dict
    rest: np.ndarray
    normals: np.ndarray
    dye: np.ndarray


def wrist_shading(s, at, n, weights):
    """Blend the wrist normals into the exposed rounded end of Hand::Flesh."""
    for side, (_, fore, _) in ARM.items():
        wrist = TWIST[side]
        ids = np.flatnonzero(weights[wrist] > .72)
        straight = road.between(s.at[wrist] - s.at[fore], (0., 1., 0.)).T
        q = (at[ids] - s.at[wrist]) @ straight
        size = 24. * (1. + .05 * ramp(0., -7.2, q[:, 1]))
        # Match both flat faces and the four rounded corners of the hand.
        cross = q[:, (0, 2)]
        offset = np.maximum(abs(cross) - size[:, None] * (.0125, .057), 0.)
        radial = np.sign(cross) * offset
        r = np.linalg.norm(radial, axis=1)
        facing = road.unit(radial) @ straight[:, (0, 2)].T
        amount = ramp(-6., -3.1, q[:, 1]) * ramp(.2, 1.5, r)
        n[ids] = road.unit(n[ids] + (facing - n[ids]) * amount[:, None])


def ease_elbows(p, faces):
    """Space the narrow edges at the inner crook along the skin."""
    x, y, z = p.T
    inside = bell(abs(x), 43., 4.) * bell(y, 15., 4.) * bell(z, 152., 4.)
    shift = soften(p, faces, .42 * inside, 3) - p
    n = road.normals(p, faces)
    p += shift - n * (shift * n).sum(1)[:, None]


def bind_joints(p, weights):
    """Keep the rib wall still as the shoulder rises and the elbow folds."""
    x, y, z = p.T
    outer = abs(x)

    def patch(a, b, c, width, depth, height):
        return bell(outer, a, width) * bell(y, b, depth) * bell(z, c, height)

    # In the open stance, the armpit has two opposing folds. Let the cap
    # turn with the arm, keeping the inner ends of both folds on the ribs.
    shoulder = (.14 * patch(27., 2., 181., 6., 8., 7.)
                - .185 * patch(23., -5., 170., 7., 6., 11.)
                - .7 * patch(20., 12., 171., 6., 8., 8.4))
    girdle = ('ClavicleL', 'ClavicleR', *BICEP.values(), *(a for a, _, _ in ARM.values()))
    ribs = np.exp(-patch(16., -3., 153., 7., 8., 7.))
    for key in girdle:
        weights[key] *= ribs

    # Free the inside elbow from the flank. Carry the crease with the
    # first forearm section instead of drawing it back with the biceps.
    crease = patch(43., 13., 156., 8., 5., 8.)
    for side, (arm, _, _) in ARM.items():
        weights[arm] *= np.exp(shoulder)
        weights[BICEP[side]] *= np.exp(-.3 * crease)
    weights['Chest'] *= np.exp(-1.35 * patch(42., 9., 156., 10., 12., 8.))
    # Hold the iliac crest against the hip during a deep twist.
    weights['Pelvis'] *= np.exp(.22 * patch(18., 5., 137., 7., 8., 9.))
    total = sum(weights.values())
    for w in weights.values():
        w /= total

    # The throat turns below the hairline. Keep the outside of the
    # trapezius moving with the collar, even when the head turns away.
    h = z - .15 * (y - 6.) - .6 * outer - 2. * ramp(4., -8., y)
    neck = ramp(190., 210., h)
    head = ramp(203., 215., z - .2 * (y - 6.))
    blend = .78 * ramp(187., 196., z) * ramp(19., 8., outer)
    blend = np.maximum(blend, ramp(202., 211., z) * ramp(18., 10., outer))
    anchor = blend * (1. - neck)
    keep = .89 * anchor
    collar = sum(weights[k] for k in girdle)
    for key, w in weights.items():
        w *= 1. - blend + keep if key in girdle else 1. - blend
    weights['Chest'] += anchor - keep * collar
    weights['Neck'] += blend * neck * (1. - head)
    weights['Head'] += blend * neck * head


def fit(body, names):
    """The form used to check and cut clothes. Keep its bind pose for the next fitting."""
    opened = measures(body)
    p, faces, weights = form(opened)
    arms = forearms(body, opened.s, names)
    p, faces, weights, dye, portion = join(opened.s, (p, faces, weights, np.zeros_like(p)), arms)
    cast = p.copy()
    p, paint = finish(opened, p, faces, weights, dye, portion)
    for side, (arm, fore, _) in ARM.items():
        s = opened.s
        wrist = TWIST[side]
        offset = p - s.to[fore]
        axis = s.to[wrist] - s.to[fore]
        span = np.linalg.norm(axis)
        along = offset @ norm(axis)
        # Keep the last few centimeters fitted to the wrist ring. Above
        # that, let each section turn together instead of pulling the two
        # sides of the same cross section in different directions.
        total = weights[fore] + weights[wrist]
        end = ramp(span - 8., span - 4., along) * ramp(.6, .97, total)
        p += (cast - p) * end[:, None]
        turn = ramp(-1., span - 4., along)
        seam = ramp(-2.8, 1.1, offset @ norm(s.to[fore] - s.to[arm]))
        share = portion * seam * ramp(span - 4., span - 8., along)
        weights[wrist] += share * (total * turn - weights[wrist])
        weights[fore] = total - weights[wrist]
    taper(opened.s, p, weights)
    ease_elbows(p, faces)
    bind_joints(p, weights)
    roll_weights(weights)
    normal = road.normals(p, faces)
    at, shading = opened.rest(p, normal, weights)
    wrist_shading(opened.s, at, shading, weights)
    if not np.isfinite(at).all() or not np.isfinite(paint).all() or np.min(sum(weights.values())) < .9999:
        raise ValueError('Incomplete binding or paint on Rowan')
    return Surface(opened, p, faces, weights, at, shading, paint)


def exposed_arms(body):
    """Cut the visible arms from the fitted skin, folding the top inside each sleeve."""
    surface = body.form
    s, p, w = surface.open.s, surface.points, surface.weights
    # The old casts supplied the two lower arms for fitting. Replace them
    # with the finished shape so both sides of the cuff bend as one.
    keep = ~np.char.startswith(body.names, 'hand')
    ids = keep.cumsum() - 1
    body.faces = [tuple(ids[i] for i in f) for f in body.faces if keep[f[0]]]
    body.names = np.asarray(body.names)[keep].tolist()
    for prop in ('points', 'shade', 'guard', 'dye', 'table'):
        setattr(body, prop, getattr(body, prop)[keep])
    for side, (upper, fore, _) in ARM.items():
        axis = norm(s.to[fore] - s.to[upper])
        down = (p - s.to[fore]) @ axis
        arm = sum(w[k] for k in (upper, BICEP[side], fore, *roll_bones(side), TWIST[side]))
        faces = surface.faces[((arm > .65) & (down > -13.))[surface.faces].all(1)]
        use, remap = np.unique(faces.ravel(), return_inverse=True)
        first = len(body.points)
        body.faces.extend(map(tuple, first + remap.reshape(-1, 3)[:, ::-1]))
        body.names.extend(['hand' + SIDE[side]] * len(use))
        total = sum(w[k][use] for k in body.bones)
        weights = {k: w[k][use] / total for k in body.bones}
        # Narrow the upper end toward the axis. Surface normals in a
        # fold can cross one another inside a bent sleeve.
        center = s.to[fore] + down[use, None] * axis
        inset = .48 * ramp(-5.8, -12., down[use])
        hidden = p[use] + inset[:, None] * (center - p[use])
        points, _ = surface.open.rest(hidden, np.zeros_like(hidden), weights)
        body.table = np.vstack([body.table, np.column_stack(list(weights.values()))])
        body.guard = np.vstack([body.guard, posed(body.s, points, weights)])
        body.points = np.vstack([body.points, points])
        body.shade = np.vstack([body.shade, surface.normals[use]])
        body.dye = np.vstack([body.dye, surface.dye[use]])


def neckline(m, surface):
    """Keep the part of the fitting surface visible in the open collar.

    Its paint and weights continue below the laces. Turn the cut edge
    into the body under the cloth so a turning head never uncovers it.
    """
    import figure as kit
    from mathutils import Vector

    x, y, z = surface.rest.T
    bottom = 192. - 13. * ramp(4., 14., y) * ramp(15., 6., abs(x))
    margin = np.minimum(z - bottom, 16. - abs(x))
    faces = surface.faces[(margin[surface.faces] > 0.).all(1)]
    ids, index = np.unique(faces.ravel(), return_inverse=True)
    first = len(m.vertices)
    n = surface.normals[ids]
    p = surface.rest[ids] - n * (2.1 * ramp(4.5, 0., margin[ids]))[:, None]
    m.vertices.extend(Vector(point) for point in road.swap(p).tolist())
    m.faces.extend(map(tuple, (index.reshape(-1, 3)[:, ::-1] + first).tolist()))
    m.leans.update((first + i, (Vector(q), 1.)) for i, q in enumerate(road.swap(n).tolist()))
    m.dyes.extend(np.column_stack([surface.dye[ids], np.ones(len(ids))]).ravel().tolist())
    m.regions.extend([kit.NECK] * len(ids))
    m.finishes.extend([kit.SKIN] * len(ids))
    m.locks.extend([0] * len(ids))
    m.expression.extend([(0., 0.)] * len(ids))

    def weights(i):
        j = ids[i - first]
        return {k: float(w[j]) for k, w in surface.weights.items() if w[j] > .004}

    return weights

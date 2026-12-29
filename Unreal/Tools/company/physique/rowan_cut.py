"""Ease Rowan's existing clothes over his own moving skin."""
import numpy as np
from mathutils.bvhtree import BVHTree

from .. import road
from ..anatomy import SIDE
from ..forge import norm, ramp
from ..road import ARM, BICEP, LEG
from .rowan_finish import arm_axes
from .rowan_form import bell, posed, roll_weights, triangles
from .rowan_skin import fit


def neighbors(p, faces):
    """Edges and inverse lengths. Keep distinct pieces of the garment separate."""
    a = faces.ravel()
    b = faces[:, (1, 2, 0)].ravel()
    edges = np.unique(np.sort(np.stack([a, b], 1), axis=1), axis=0)
    i, j = np.vstack([edges, edges[:, ::-1]]).T
    inverse = 1. / np.maximum(.45, np.linalg.norm(p[i] - p[j], axis=1))
    return i, j, inverse


def spread(p, faces):
    i, j, inverse = neighbors(p, faces)
    total = np.bincount(i, inverse, minlength=len(p))
    weight = inverse / np.maximum(.001, total[i])

    def mix(values, steps, share):
        result = values.copy()
        for _ in range(steps):
            mean = np.stack([np.bincount(i, v[j] * weight, minlength=len(p)) for v in result.T], axis=1)
            result += share * (mean - result)
            result[total == 0.] = values[total == 0.]
        return result

    return mix


def ease(surface, p, faces, names):
    """Spread pressure over the cloth, keeping the folds, seams and raised laces."""
    tree = BVHTree.FromPolygons(surface.points.tolist(), surface.faces.tolist(), all_triangles=True)
    i, j, g = neighbors(p, faces)
    weight = np.maximum(np.bincount(i, weights=g, minlength=len(p)), .001)
    normals = road.normals(p, faces)

    def average(move):
        q = np.stack([np.bincount(i, g * v[j], minlength=len(p)) for v in move.T], 1)
        return q / weight[:, None]

    room = np.where(np.char.startswith(names, 'shoe'), .65, np.where(np.char.startswith(names, 'trousers'), .85, 1.22))
    for _ in range(4):
        gap, n, _, _ = measure(tree, p)
        # Ignore the lining and the far side of a fold.
        facing = (normals * n).sum(1)
        pressure = np.clip(room - gap, 0, 2.1) * ramp(-.35, .7, facing) * ramp(-6., -3., gap)
        pressure *= .8 + .2 * ramp(180., 160., p[:, 2])
        move = pressure[:, None] * n
        for _ in range(11):
            move = move * .24 + average(move) * .76
        p += move
    return tree


def measure(tree, p):
    hits = [tree.find_nearest(q) for q in p]
    closest = np.array([tuple(hit[0]) for hit in hits])
    normals = np.array([tuple(hit[1]) for hit in hits])
    indices = np.array([hit[2] for hit in hits])
    return ((p - closest) * normals).sum(1), normals, indices, closest


def trousers(s, p, labels):
    """Fit the thigh, leave room for the kneecap and open the cuff over the boot."""
    x, y, z = p.T.copy()
    cloth = np.char.startswith(labels, 'trousers')
    shoe = np.char.startswith(labels, 'shoe')
    for side, chain in LEG.items():
        hip, knee, ankle = [s.to[k] for k in chain]
        center = hip[0] + ramp(hip[2], knee[2], z) * (knee[0] - hip[0])
        center += ramp(knee[2], ankle[2], z) * (ankle[0] - knee[0])
        lateral = (x - center) * side
        lower = ramp(120., 105., z) * ramp(0., 4., x * side)
        outer = ramp(1., 9., lateral)
        inner = ramp(-1., -8., lateral)
        above = bell(z, 98., 16.5)
        width = 1.42 * bell(z, 69., 8.) + .94 * bell(z, 20., 17.) + .42 * bell(z, 40., 9.)
        p[:, 0] += side * lower * cloth * ((outer - .92 * inner) * width - 2. * outer * above)
        p[:, 1] -= lower * cloth * .45 * above * np.tanh(y / 8.)
        p[:, 0] += shoe * lower * (x - ankle[0]) * (.089 + .194 * bell(z, 10., 7.))


def fit_cuffs(s, p, labels):
    """Follow the widened calves and carry the trouser folds into the boots."""
    x, _, z = p.T.copy()
    lower = np.char.startswith(labels, 'trousers')
    boot = np.char.startswith(labels, 'shoe')
    for side, chain in LEG.items():
        hip, knee, ankle = [s.to[j] for j in chain]
        center = hip[0] + ramp(hip[2], knee[2], z) * (knee[0] - hip[0])
        center += ramp(knee[2], ankle[2], z) * (ankle[0] - knee[0])
        r = (x - center) * side
        part = ramp(0., 5., side * x) * ramp(3., 10., z)
        inner = ramp(-1., -6.5, r)
        outer = ramp(1., 7., r)
        ease = 1.25 * bell(z, 21., 13.) + .55 * bell(z, 39., 12.) + .68 * bell(z, 64., 10.)
        leg = .63 * bell(z, 23., 15.) * outer - ease * inner
        foot = bell(z, 12., 7.) * (.51 * outer - .73 * inner)
        p[:, 0] += side * part * (lower * leg + boot * foot)


def seams(s, p, labels):
    x, y, z = p.T.copy()
    sleeve = np.char.startswith(labels, 'sleeve')
    shirt = np.char.startswith(labels, 'shirt')
    leg = np.char.startswith(labels, 'trousers')
    shoe = np.char.startswith(labels, 'shoe')
    # A little more fullness on the guard side where the arm comes across the body.
    shoulder = 1.46 * bell(x, 31., 7.) * bell(y, 12., 7.) * bell(z, 193., 8.3) * (sleeve | shirt)
    p[:, 0] += shoulder * (1.5 * shirt - .84 * sleeve)
    p[:, 1] += 1.78 * shoulder
    p[:, 2] += .83 * shoulder
    seat = 1.75 * bell(abs(x), 4., 5.) * bell(y, -12.6, 5.8) * bell(z, 105., 7.) * leg
    p[:, 1] -= seat * 1.48
    p[:, 0] -= seat * np.sign(x) * .72
    front = .4 * bell(z, 148., 7.5) * ramp(6., 14., y) * shirt
    p[:, 1] += .84 * front
    p[:, 0] += .38 * front * np.sign(x)
    # Smooth the underside without changing the contact point near the ball of the foot.
    sole = ramp(-1., -4., z) * np.char.startswith(labels, 'shoe sole')
    p[:, 2] += .99 * sole * (-5.3 - p[:, 2])
    for side, (_, _, foot) in LEG.items():
        ankle = s.to[foot]
        part = shoe * (x * side > 0.) * bell(z, 14., 3.6)
        p[:, :2] += .088 * part[:, None] * (p[:, :2] - ankle[:2])


def drape(surface, tree, p, faces, labels, weights):
    """Let the cloth above a moving joint turn with the underlying skin."""
    smooth = spread(p, faces)
    normals = road.normals(p, faces)
    gap, n, ids, closest = measure(tree, p)
    x, _, z = p.T.copy()
    cloth = np.char.startswith(labels, 'shirt')
    sleeve = np.char.startswith(labels, 'sleeve')
    leg = np.char.startswith(labels, 'trousers')
    shoe = np.char.startswith(labels, 'shoe')
    # Interpolate from the three corners of the nearest triangle.
    corners = surface.faces[ids]
    distance = np.linalg.norm(surface.points[corners] - closest[:, None, :], axis=2)
    share = 1. / np.maximum(.075, distance)
    share /= share.sum(1, keepdims=True)
    skin = surface.weights
    target = np.stack([(skin[k][corners] * share).sum(1) if k in skin else np.zeros(len(p)) for k in weights], 1)
    basis = np.stack(list(weights.values()), axis=1)

    def jump(parts):
        active = [i for i, name in enumerate(weights) if any(part in name for part in parts)]
        return abs(target[:, active].sum(1) - basis[:, active].sum(1))

    # Do not pick up a different limb just because it touches the cloth.
    shift = .92 * cloth * ramp(123., 155., z) * ramp(208., 202., z)
    shift += .95 * sleeve * ramp(143., 159., z)
    shift += .91 * leg * ramp(12., 37., z)
    shift *= 1. - ramp(.46, .93, jump(('Arm', 'Clavicle', 'Forearm', 'Grip')))
    shift *= 1. - ramp(.56, .86, jump(('Thigh', 'Calf')))
    shift *= ramp(7., 3., abs(gap))
    cap = ramp(7., 17., abs(x)) * ramp(167., 193., z) * (sleeve | cloth)
    shift += cap * (1. - shift) * ramp(11., 4.5, abs(gap))
    fit = smooth(np.column_stack([target * shift[:, None], shift]), 4, .76)
    follow = np.clip(fit[:, -1], 0., 1.)
    scale = np.maximum(.001, fit[:, :-1].sum(1))
    blend = basis * (1. - follow[:, None]) + fit[:, :-1] * (follow / scale)[:, None]
    blend += cap[:, None] * .66 * (target - blend)
    blend = np.clip(blend, 0., 1.)
    blend /= np.maximum(.0001, blend.sum(1, keepdims=True))
    for prior, result in zip(weights.values(), blend.T):
        prior[:] = result

    # Let the cloth float over the moving surface. Pin the sole to the floor.
    boot = ramp(1., 6., z) * shoe
    room = 1. + .56 * cap + .37 * leg + .32 * (boot + .5 * sleeve)
    active = 1. - shoe + ramp(1., 5., z) * shoe
    for turn in range(4):
        if turn:
            gap, n, _, _ = measure(tree, p)
        facing = (normals * n).sum(1)
        pressure = ramp(-2.8, -.9, gap) * ramp(.03, .64, facing) * active * np.clip(room - gap, 0., 1.5)
        p += .87 * smooth(n * pressure[:, None], 3, .59)
    collar = .27 * bell(z, 195., 8.7) * ramp(11., 19., abs(x)) * (cloth | sleeve)
    p[:, 2] += collar
    p[:, 0] += .27 * collar * np.sign(x)


def sleeves(s, p, labels, weights):
    """Lift the inside of a rolled cuff and carry it with the upper arm."""
    x, y, z = p.T.copy()
    for side, tag in SIDE.items():
        arm, fore, _ = ARM[side]
        along, _, edge, _, across = arm_axes(p, s, side)
        axis = norm(s.to[fore] - s.to[arm])
        sleeve = labels == 'sleeve' + tag
        inside = ramp(-1., -11., across)
        fold = sleeve * inside * ramp(8.5, 24.5, along)
        cuff = ramp(27., 38., along)
        rise = (5.55 if side > 0 else 2.55) * np.maximum(.1, -across / 12.)
        p += np.outer(fold * rise * (1. - .55 * cuff), edge)
        p -= np.outer(fold * 1.6 * (1. + (1.6 if side > 0 else -.7) * cuff), axis)
        hold = sleeve * (.8 * inside + .2) * ramp(13.5, 29., along) * .88
        total = np.zeros(len(p))
        for name in ('Chest', 'Spine', 'ClavicleR' if side < 0 else 'ClavicleL'):
            take = weights[name] * hold
            weights[name] -= take
            total += take
        roll = ramp(17., 36., along)
        weights[arm] += total * (1. - roll)
        weights[BICEP[side]] += total * roll

    # Close the shoulder seam when the guide arm crosses the chest.
    seam = 2.3 * bell(x, 30., 7.) * bell(y, 16., 9.) * bell(z, 187., 8.3)
    guard = labels == 'sleeveFar'
    trunk = labels == 'shirt'
    p[:, 0] += seam * (1.4 * trunk - 1.2 * guard)
    p[:, 1] += seam * (1.1 * trunk + 1.8 * guard)
    p[:, 2] += seam * (.45 * trunk + .8 * guard)
    p[:, 1] += .75 * bell(abs(x), 18., 6.) * bell(y, 16., 7.) * bell(z, 186., 7.) * trunk
    for side, tag in SIDE.items():
        arm, fore, _ = ARM[side]
        along, _, edge, _, across = arm_axes(p, s, side)
        sleeve = labels == 'sleeve' + tag
        band = sleeve * ramp(8., 24., along) * ramp(43., 31., along)
        room = band * ramp(2.7, 11., across) * (1.25 if side > 0 else .22)
        p += np.outer(room - .88 * sleeve * bell(along, 17., 9.) * ramp(7., 15., across), edge)
        p -= np.outer(.27 * band * ramp(0., -6., across), norm(s.to[fore] - s.to[arm]))


def adjust(body, surface, names):
    """Check the two layers in the open pose and carry the cut back into guard."""
    # Keep the same bones on both layers before transferring a sleeve's weights.
    bound = dict(zip(body.bones, body.table.T))
    roll_weights(bound)
    body.bones = list(bound)
    body.table = np.column_stack(list(bound.values()))
    cloth = ~np.char.startswith(names, 'hand')
    weights = dict(zip(body.bones, body.table[cloth].T))
    tri = triangles(body.faces)
    faces = (cloth.cumsum() - 1)[tri[cloth[tri].all(1)]][:, ::-1]
    labels = names[cloth]
    guard = body.guard[cloth]
    at, _ = body.rest(guard, np.zeros_like(guard), weights)
    s = surface.open.s
    p = posed(s, at, weights)
    x, y, z = p.T.copy()
    for side, tag in SIDE.items():
        arm, fore, _ = ARM[side]
        center = s.to[arm]
        axis = norm(s.to[fore] - center)
        lateral = -side * norm(np.cross([0, 1, 0], axis))
        front = -side * norm(np.cross(axis, lateral))
        d = p - center
        along, across = d @ axis, d @ lateral
        # Seat the shoulder seam over the biceps and the back of the cap.
        near = ramp(-7., 8., along) * ramp(37., 23., along) * ramp(-12., -3., across)
        part = ramp(21., 12., np.hypot(d @ front, across))
        p += np.outer((1.88 if side > 0 else -1.53) * near * part, front)
        p[:, 2] += 1.05 * ramp(18., 27., x * side) * ramp(164., 187., z) * ramp(14., 7., along)
        # Ease the top of a boot over the anklebones.
        ankle = s.to[LEG[side][2]]
        boot = np.char.startswith(labels, 'shoe') & (x * side > 0.)
        p[:, 0] += .122 * (x - ankle[0]) * ramp(7., 1., abs(z - ankle[2])) * boot
    p[:, 1] -= 2.65 * ramp(182., 198., z) * ramp(6., 21., y) * ramp(24., 7., abs(x))
    tree = ease(surface, p, faces, labels)
    # The sole should land on the same plane as the equipped boot.
    shoes = np.char.startswith(labels, 'shoe')
    p[shoes, 2] += .39 * ramp(6., .5, p[shoes, 2])
    trousers(s, p, labels)
    fit_cuffs(s, p, labels)
    seams(s, p, labels)
    drape(surface, tree, p, faces, labels, weights)
    sleeves(s, p, labels, weights)
    rest, _ = surface.open.rest(p, np.zeros_like(p), weights)
    # Where the shirt sits inside the belt it travels mostly with
    # the pelvis. Blend back to the turning spine above the band.
    waist = np.char.startswith(labels, 'shirt')
    anchor = .68 * waist * ramp(116., 131., rest[:, 2]) * ramp(146., 138., rest[:, 2])
    for bone, values in weights.items():
        values *= 1. - anchor
        if bone == 'Pelvis':
            values += anchor
    body.table[cloth] = np.stack(list(weights.values()), axis=1)
    body.guard[cloth] = posed(body.s, rest, weights)


def fit_clothes(body, names):
    body.form = fit(body, names)
    adjust(body, body.form, names)

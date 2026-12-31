"""The continuous surface underneath Aspen's equipment.

Build this in the art tools to fit a garment or take the region it reveals.
It stops inside the jaw and at the wrists. The portrait and animated hands
meet it there. No second body is exported under the player's clothes.
"""
from copy import copy
from dataclasses import dataclass

import numpy as np

from bestiary import FINISH
from .. import road
from ..figure import pigment
from ..forge import R, carve, norm, ramp, rod, smax, smin
from ..road import ARM, LEG, NEAR, SIDE, TWIST
from .aspen import Traveler, among, bell


SKIN_REPEAT = FINISH['Skin'][1]


def skin_height(z):
    """Centre the grain between the soles and the fine torso detail. Half-precision
    texture coordinates would otherwise lose the short edges at this height.
    Shifting by complete tiles preserves the pattern at the wrist and neck."""
    return z - 10 * SKIN_REPEAT


@dataclass
class Surface:
    # Company axes and winding, like the points in road.Body before join().
    points: np.ndarray
    normals: np.ndarray
    faces: np.ndarray
    dye: np.ndarray
    weights: dict
    # Same indices in the open fitting pose, before and after sizing.
    cast: np.ndarray
    guard: np.ndarray


def open_guard(hero):
    """Keep both limbs clear of the trunk while the skin is made. Turn each
    chain around its own joints. Its rest lengths and grip seats never change."""
    def rotation(m):
        axis = np.array([m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1]])
        return norm(axis) * np.arccos(np.clip((np.trace(m) - 1.) * .5, -1., 1.))

    s, guard = hero.s, dict(hero.size['guard'])
    for side in SIDE:
        upper, lower, grip = ARM[side]
        arm = norm(s.to[lower] - s.to[upper])
        shaft = norm(s.to[TWIST[side]] - s.to[lower])
        lift = road.between(arm, norm(np.array((side * .69, .028, -.74))))
        bend = road.between(lift @ shaft, norm(np.array((side * .58, .38, -.79)))) @ lift
        for bone, turn in ((upper, lift), (lower, bend), (grip, bend)):
            guard[bone] = rotation(turn @ road.spin(guard[bone]))
        thigh, calf, foot = LEG[side]
        for bone, child, direction in [(thigh, calf, (side * .145, .07, -1.)), (calf, foot, (side * .06, -.05, -1.))]:
            turn = road.between(s.to[child] - s.to[bone], norm(np.array(direction)))
            guard[bone] = rotation(turn @ road.spin(guard[bone]))
    fit = road.Guard(True, {k: road.swap(p) for k, p in s.at.items()}, guard, hero.size['yaw'], hero.size['palm'], hero.size['heels'])
    # The lowered arm has its own bend plane. Match Anatomy::Flesh at the
    # elbow instead of carrying the shoulder's roll all the way to it.
    for side, fold in ((NEAR, 29.), (road.FAR, 53.5)):
        upper, fore, grip = ARM[side]
        twist = road.BICEP[side]
        bind = road.hinge(fit.at[grip], fit.at[fore], fit.at[upper])
        hinge = road.hinge(fit.to[TWIST[side]], fit.to[fore], fit.to[upper])
        fit.turn[twist] = road.spin(hinge[:, 0] * np.radians(fold)) @ hinge @ bind.T
        fit.to[twist] = fit.to[upper] + fit.turn[twist] @ (fit.at[twist] - fit.at[upper])
    return fit


def undress(hero):
    """Take the size from the hero and the limb girths from the anatomy,
    without the fullness of trousers, sleeves and boots."""
    body = copy(hero)
    body.bare = body.loose = False
    body.s = s = open_guard(hero)
    body.hands = {k: s.reach(None, k) for k in SIDE}
    body.girths = dict(hero.girths)
    # A belt can take the twist in a short span. On bare skin carry it
    # gradually from the pelvis to the bottom of the ribs.
    body.size = dict(hero.size, foot=(1.21, 1.26, 1.41), pelvis=(141., 107.), ribs=(125., 159.))
    for side in SIDE:
        body.hands[side].s = s
        for zone in ('Bicep', 'Leg', 'Shin'):
            t = body.girths[zone, side][0]
            if zone == 'Bicep':
                wide = 1.13 + .08 * ramp(.14, .65, t)
                deep = 1.16 + .07 * ramp(.2, .68, t)
            elif zone == 'Leg':
                wide = 1.105 + .119 * bell(t, .31, .29) - .047 * ramp(.54, .99, t)
                deep = 1.11 + .088 * bell(t, .31, .27) - .072 * ramp(.54, .99, t)
            else:
                wide = 1.045 + .017 * bell(t, .30, .24) + .02 * ramp(.75, 1., t)
                deep = 1.048 + .068 * bell(t, .33, .20) + .018 * ramp(.65, 1., t)
            body.girths[zone, side] = t, wide, deep, t * 0, t * 0
    return body


def throat(p):
    """One continuous surface from the collarbones to the underside of the jaw."""
    rows = np.array([(180, 1.9, 11.2, 8.7), (184, 2.9, 7.3, 6.86), (187.5, 3.7, 5.88, 6.08), (191, 4.9, 5.39, 5.8),
                     (195, 6.6, 5.34, 5.7), (199, 8.2, 5.3, 5.8), (204, 9.8, 5.2, 5.6)]).T
    x, y, z = p.T
    mid, width, depth = (np.interp(z, rows[0], k) for k in rows[1:])
    tendon = .12 * bell(np.abs(x), 2.1 + .15 * (z - 185), 1.1) * bell(z, 190., 5.5)
    d = (np.hypot(x / width, (y - mid) / depth) - 1.) * depth - tendon * ramp(5., 9., y)
    return smax(d, np.maximum(180. - z, z - 204.), 2.).astype(R) / 1.21


def join(body, form, p, bind=False):
    """Sample the signed fields and their share of the same unbroken skin."""
    x, y, z = p.T
    s = body.s
    trunk = among(p, (z > 73) & (z < 172) & (np.abs(x) < 36) & (np.abs(y) < 32), form.torso)
    neck = among(p, (z > 136) & (np.abs(x) < 29) & (np.abs(y) < 39), lambda v: throat(body.trunk(v)))
    d = smin(trunk, neck, 3.05)
    parts = {'Body': (d, 1.)}
    for side, tag in SIDE.items():
        up = among(p, (z > 61) & (z < 173) & (x * side > -8), lambda v: form.upper(side, v))
        lower = among(p, rod(p, s.elbow[side], s.wrist[side], 14.) < 0, body.hands[side].skin)
        leg = among(p, (z < 117) & (z > -5) & (x * side > -8), lambda v: form.leg(side, v))
        foot = among(p, (z < 23) & (x * side > -8), lambda v: form.foot(side, v))
        d = smin(d, smin(up, lower, 1.7), 1.9)
        # The foot and shin overlap at the ankle. Avoid adding a
        # second collar of volume over the two bony landmarks.
        d = smin(d, smin(leg, foot, 1.06), 3.1)
        if bind:
            elbow = body.crease(p, {'Hand' + tag: np.zeros(len(p))}, side == NEAR)['Elbow' + tag]
            arm, base = np.minimum(up, lower), np.minimum(leg, foot)
            knee = ramp(-7., 7., .5 * (s.thigh[side](p)[:, 2] - s.thigh[side].long + s.shin[side](p)[:, 2]))
            ankle = ramp(17., 6., z)
            parts['Bicep' + tag] = arm, 1. - elbow
            parts['Elbow' + tag] = arm, elbow
            parts['Leg' + tag] = base, 1. - knee
            parts['Leg' + tag + 'Shin'] = base, knee * (1. - ankle)
            parts['Leg' + tag + 'Foot'] = base, knee * ankle
    if not bind:
        return d.astype(R)
    amounts = {k: np.exp(-np.clip(v - d, -4, 60) / 1.45) * w for k, (v, w) in parts.items()}
    total = sum(amounts.values())
    return {k: w / total for k, w in amounts.items()}


def smooth(values, edges, rounds, fraction=.5):
    a, b = edges.T
    count = np.maximum(1, np.bincount(a, minlength=len(values)))
    for _ in range(rounds):
        mean = np.stack([np.bincount(a, weights=w[b], minlength=len(values)) / count for w in values.T], -1)
        values = values + (mean - values) * fraction
    return values


def ease_joints(body, points, edges, weights, step):
    """Spread the bend over a band of skin. Use neighbours on the surface
    so that the inner arm doesn't stick to the side when the elbow drops."""
    a, b = edges.T

    def ease(rate, rounds):
        inside = (rate[a] > 0.) | (rate[b] > 0.)
        ids, where = np.unique(np.r_[a[inside], b[inside]], return_inverse=True)
        src, other = np.split(where, 2)
        local = weights[ids]
        used = np.any(local > 0., axis=0)
        amount = .52 * rate[ids]
        rows = local[:, used].T.copy()
        count = np.maximum(1, np.bincount(src, minlength=len(ids)))
        # Each pass diffuses by one edge. Keep the physical width when the
        # casting resolution changes.
        for row in rows:
            for _ in range(round(rounds * (.36 / step) ** 2)):
                row += amount * (np.bincount(src, weights=row[other], minlength=len(ids)) / count - row)
        local[:, used] = rows.T
        weights[ids] = local / local.sum(1, keepdims=True)

    def band(v, lo, hi):
        return ramp(lo - 4, lo, v) * ramp(hi + 4, hi, v)

    x, _, z = points.T
    ease(band(z, 156., 182.) * band(abs(x), 9., 27.), 840)
    ease(band(z, 95., 108.) * ramp(14., 10., abs(x)), 390)
    ease(band(z, 53., 69.), 340)
    for side in SIDE:
        elbow = body.s.to[ARM[side][1]]
        ease(ramp(16., 9., np.linalg.norm(points - elbow, axis=1)), 275)


def skin_weights(body, v, bind, guard, edges, step):
    x, _, z = v.T
    for side, tag in SIDE.items():
        arm, leg = 'Bicep' + tag, 'Leg' + tag
        transfer = bind[arm] * ramp(132., 150., z) * ramp(20., 9., x * side)
        bind['Body'] += transfer
        bind[arm] -= transfer
        high = bind[leg] * ramp(83., 98., z)
        bind['Body'] += high
        bind[leg] -= high
    for side, tag in SIDE.items():
        outer = bind['Body'] * ramp(98., 79., z) * ramp(1., 10., x * side) * ramp(65., 74., z)
        bind['Body'] -= outer
        bind['Leg' + tag] += outer
    weights = body.skin('anatomy', v, bind, guard)
    weights['Bodice'] = weights['Chest'] * body.support(v)
    weights['Chest'] -= weights['Bodice']
    head, neck = ramp(188., 199., guard[:, 2]), ramp(183., 191., guard[:, 2])
    for key in weights:
        weights[key] *= 1. - neck
    weights['Head'], weights['Neck'] = neck * head, neck * (1. - head)
    table = smooth(np.stack(list(weights.values()), -1), edges, 9)
    ease_joints(body, guard, edges, table, step)
    result = dict(zip(weights, table.T))
    shoulders(body, guard, result)
    return result


def refine_navel(form, v, points, faces, weights, step):
    """Split shared edges only near the recess. Faces on the edge of the
    patch get the same midpoints, so there is no join to open in a bend."""
    count = max(0, round(np.log2(step / .045)))
    for i in range(count):
        x, y, z = form.spine(v).T
        radius = 1.4 + 1.75 * .5 ** i
        inside = (y > 4.) & (x ** 2 + ((z - form.NAVEL) * .79) ** 2 < radius ** 2)
        near = np.any(inside[faces], axis=1)
        tri = faces[near]
        segments = np.stack([tri, np.roll(tri, -1, axis=1)], -1)
        split = np.any(inside[segments], axis=2)
        edges, idx = np.unique(np.sort(segments[split], axis=1), axis=0, return_inverse=True)
        mid = np.full(tri.shape, -1, faces.dtype)
        mid[split] = len(v) + idx.ravel()
        # Each nearby triangle has two or three split edges. Rotate the
        # indices so that a possible uncut edge always comes last.
        turn = (np.argmin(mid, axis=1) + 1) % 3
        j = (np.arange(3)[:, None] + turn) % 3
        a, b, c = tri[np.arange(len(tri)), j]
        ab, bc, ca = mid[np.arange(len(tri)), j]
        new = [(ab, b, bc)]
        cut = ca >= 0
        for corners in ((a, ab, ca), (ab, bc, ca), (ca, bc, c)):
            new.append(tuple(k[cut] for k in corners))
        for corners in ((a, ab, c), (ab, bc, c)):
            new.append(tuple(k[~cut] for k in corners))
        faces = np.concatenate([faces[~near]] + [np.column_stack(t) for t in new])

        lo, hi = edges.T

        def grow(array):
            return np.concatenate([array, .5 * (array[lo] + array[hi])])

        v, points = grow(v), grow(points)
        weights = {k: grow(w) for k, w in weights.items()}
    return v, points, faces, weights


def abdomen(form, cast, guard):
    """Place the waist below the ribs. The flanks open out before they
    reach the navel. Keep the centre gently rounded into the pelvis."""
    q = form.spine(cast)
    x, y, z = q.T
    trunk = ramp(20., 14., abs(x)) * ramp(19., 14., abs(y))
    guard[:, 0] *= 1. + trunk * (.138 * bell(z, 116., 6.55) - .10 * bell(z, 126.6, 3.82))
    front = trunk * ramp(2., 8., y)
    curve = .136 * bell(x, 0., 1.65) + .15 * bell(abs(x), 6.65, 2.3) - .32 * bell(abs(x), 10., 2.8)
    guard[:, 1] += front * (bell(z, 114.4, 9.) * curve - .24 * bell(z, 109., 6.5) * bell(abs(x), 10., 2.7)
                            + .09 * bell(z, 115., 4.2) * bell(x, 0., 6.3))


def fit_limbs(body, guard):
    """Keep the point of the elbow and the kneecap. Let the bellies of
    adjacent muscles meet below a continuous layer of skin."""
    s = body.s
    for side in SIDE:
        upper, lower, _ = ARM[side]
        elbow, wrist = s.to[lower], s.to[TWIST[side]]
        arm, fore = norm(elbow - s.to[upper]), norm(wrist - elbow)
        # Round the shoulder into the outside of the arm. Across the
        # armpit, leave the fold and the ribs on their own surface.
        shaft = guard - s.to[upper]
        along = shaft @ arm
        outward = norm(np.cross(arm, np.cross([1., 0., 0.], arm))) * side
        off = shaft - np.outer(along, arm)
        lateral = off @ outward
        dist = np.linalg.norm(off, axis=1)
        cap = ramp(-2.8, 3.7, lateral) * ramp(10., 5., dist) * ramp(-7., .5, along)
        guard += np.outer(2.45 * bell(along, .05, 7.45) * cap, outward)
        # Tuck the side of the cap into the front and back of the arm.
        facing = norm(np.cross([1., 0., 0.], arm))
        turn = ramp(-2., 2., lateral) * bell(along, 7., 7.) * ramp(9., 5., dist)
        guard -= np.outer(.115 * turn * ramp(-2., 3., along) * (off @ facing), facing)
        # Keep a single taper from the deltoid to the bony end of the
        # upper arm. Leave some of the difference between front and back.
        radius = 5.51 + .63 * bell(along, 15., 9.6) - .94 * ramp(22., 38., along)
        blend = .81 * ramp(9., 16., along) * ramp(39., 32., along) * ramp(7., 5.6, dist)
        guard += off * (blend * (radius / np.maximum(1., dist) - 1.))[:, None]

        # Carry the short head of the biceps up to the front of the
        # shoulder. The armpit remains on the inside of the straight arm.
        inside = ramp(2., -4., lateral) * ramp(8., 5.5, dist)
        guard -= np.outer(2.49 * inside * bell(along, 16., 6.8), outward)
        guard += np.outer(.44 * bell(along, 26., 7.5) * ramp(9., 6., dist), outward)
        # Turn the biceps toward the elbow and leave a shallow channel
        # beside the triceps below the back of the shoulder.
        back = off @ facing
        ridge = .39 * bell(along, 20., 9.5) * ramp(-2., 4., back)
        carve = .32 * bell(along, 21., 6.4) * bell(back, -1.6, 2.35)
        guard += np.outer(ridge * ramp(8., 6., dist), facing)
        guard -= np.outer(carve * ramp(1., 4., lateral) * ramp(8., 6., dist), outward)
        down, front = norm(arm + fore), norm(fore - arm)
        along = (guard - elbow) @ down
        radial = guard - elbow - np.outer(along, down)
        distance = np.linalg.norm(radial, axis=1)
        centre = (np.hypot(along, 3.5) - 2.4) * (fore @ front)
        across = radial - np.outer(centre, front)
        # The inside of the elbow needs room to fold in the guard.
        # Carry the volume to either side and down the forearm.
        radius = 4.46 + .32 * ramp(0., 9., along) + .68 * ramp(0., -11., along)
        radius += (.43 + .51 * bell(along, 5., 5.8)) * ramp(3.9, .3, across @ front)
        near = .86 * ramp(13., 3., abs(along)) * ramp(10., 7., distance)
        guard += across * (near * (radius / np.maximum(.1, np.linalg.norm(across, axis=1)) - 1.))[:, None]
        # The shield arm rolls farther at rest. Ease the outside of
        # its elbow over a broader ridge so it opens without a step.
        edge = ramp(-1., 3., radial @ outward) * ramp(8., 6., distance)
        point = .19 * bell(along, -2.9, 3.2) - .15 * bell(along, 2.1, 3.4)
        # The ridge of the upper forearm crosses the outer elbow.
        # Turn it into the biceps above the joint, taper toward the wrist.
        point += .58 * bell(along, 1.8, 8.2)
        guard += np.outer(edge * point * (1.04 if side != NEAR else .89), outward)

        hip, knee, ankle = (s.to[k] for k in LEG[side])
        axis = norm(knee - hip)
        thigh = (guard - hip) @ axis
        shin = (guard - knee) @ norm(ankle - knee)
        off = guard - hip - np.outer(thigh, axis)
        dist = np.linalg.norm(off, axis=1)
        amount = .44 * ramp(9., 22., thigh) * ramp(2., -6., shin) * ramp(15., 11., dist)
        t = thigh / np.linalg.norm(knee - hip)
        radius = 9.47 - .92 * ramp(.2, .6, t) - 2.8 * ramp(.44, .96, t)
        depth = radius + .28 * bell(t, .42, .25)
        front = (off @ norm(np.cross(axis, [1., 0., 0.]))) ** 2
        factor = np.sqrt(np.maximum(dist ** 2 - front, 0.) / radius ** 2 + front / depth ** 2)
        guard += off * (amount * (1. / np.maximum(factor, .5) - 1.))[:, None]


def shoulders(body, guard, weights):
    """Leave the roll to the outer arm. A broad transfer at the armpit
    lets the arm pass the chest without pulling a crease in the back."""
    x, y, z = guard.T
    s = body.s
    for side in SIDE:
        arm, fore, _ = ARM[side]
        twist = road.BICEP[side]
        shaft = s.to[fore] - s.to[arm]
        t = (guard - s.to[arm]) @ shaft / (shaft @ shaft)
        give = weights[twist] * ramp(.61, .33, t)
        weights[twist] -= give
        weights[arm] += give
        outer = x * side
        area = ramp(0., 10., outer) * ramp(33., 24., outer) * ramp(149., 161., z) * ramp(184., 175., z)
        total = weights[arm] + weights['Chest']
        share = weights[arm] / np.maximum(1e-6, total)
        # Spread the bend across the armpit so triangles keep their
        # area when the arm closes over the ribs in the bind pose.
        fold = 1.84 * area * share * (1. - share) * (1. - 2. * share) * total
        weights[arm] += fold
        weights['Chest'] -= fold
        blade = .6 * ramp(15., 3., outer) * ramp(181., 170., z) * ramp(4., -4., y)
        for key in (arm, twist):
            stay = weights[key] * blade
            weights[key] -= stay
            weights['Chest'] += stay


def silhouette(body, guard):
    """Carry the high hip into a continuous curve down each leg. Work in
    the open pose so widening the thigh doesn't move either foot or knee."""
    x, _, z = guard.copy().T
    flank = ramp(6., 17., abs(x)) * ramp(30., 24., abs(x)) * ramp(144., 134., z)
    guard[:, 0] += np.sign(x) * flank * (.68 * bell(z, 124.8, 8.7) + 2.72 * bell(z, 105., 15.))
    # Ease from the iliac crest into the lower curve without moving
    # the narrow point of the waist or climbing the side of the ribs.
    high = bell(z, 133.4, 9.8) * ramp(146., 137., z)
    guard[:, 0] += 1.68 * np.sign(x) * high * ramp(5., 14., abs(x)) * ramp(30., 25., abs(x))
    start = guard.copy()
    for side in SIDE:
        hip, knee, ankle = (body.s.to[k] for k in LEG[side])
        thigh, shin = knee - hip, ankle - knee
        t = (start - hip) @ thigh / (thigh @ thigh)
        u = (start - knee) @ shin / (shin @ shin)
        centre = hip + np.outer(t, thigh)
        centre += ramp(-.17, .17, u)[:, None] * (knee + np.outer(u, shin) - centre)
        radial = start - centre
        near = ramp(.03, .45, t) * ramp(.83, .35, u) * ramp(137., 121., z)
        radius = np.linalg.norm(radial, axis=1)
        near *= ramp(17., 13., radius) * ramp(0., 6., side * x)
        # The upper outside already has the width of the seat.
        near *= 1. - .82 * ramp(-.5, 7., radial[:, 0] * side) * ramp(.65, .21, t)
        fullness = .209 + .092 * ramp(.44, .93, t) - .069 * ramp(0., .26, u)
        # The adductors meet high on the inner thigh, then taper
        # into the long, quieter plane above the knee.
        volume = bell(t, .278, .25) * ramp(.02, .24, t)
        volume *= 1. - .66 * ramp(0., 10., side * radial[:, 0])
        volume *= ramp(.4, 3., side * x) * ramp(19., 13., radius)
        guard[:, 0] += .164 * volume * radial[:, 0]
        fullness -= .104 * bell(t, .76, .173)
        guard += radial * (near * fullness)[:, None] * [1., .77, .8]

    x, y, z = guard.copy().T
    outer = np.sign(x) * ramp(4., 15., abs(x)) * ramp(32., 26., abs(x))
    back = ramp(-1., -9., y) * ramp(26., 18., abs(x))
    guard[:, 0] += .34 * outer * (bell(z, 115., 9.) - .7 * bell(z, 125., 7.) + .6 * bell(z, 98., 10.))
    guard[:, 1] -= .66 * back * (1.45 * bell(z, 113., 13.) - .35 * bell(z, 101., 7.) + .4 * bell(z, 130., 8.))


def rib_cage(body, points):
    """Bring the sternum and the sides of the chest into the armholes.
    Work in the rib cage's frame. One shoulder leads in the guard."""
    pivot, frame = body.s.at['Chest'], body.s.chest.frame
    above = points[:, 2] > 130.
    out = (points[above] - pivot) @ frame + pivot
    x, y, z = out.T
    # Ease the hollow under the deltoid on the opened arm.
    out[:, 2] += 1.22 * bell(abs(x), 20., 7.2) * bell(z, 164., 11.5) * ramp(17., 6., abs(y - 2.))
    front = ramp(9., 17., y)
    out[:, 1] += (.62 * bell(z, 159.5, 4.5) - .82 * bell(z, 168., 6.)) * bell(x, 0., 4.) * front
    # The upper contour spreads toward the shoulder. Below it,
    # the surface makes a shorter turn back to the ribs.
    support = bell(abs(x), 8.8, 7.6) * front
    out[:, 1] += support * (2.34 * bell(z, 158.5, 3.43) - .44 * bell(z, 172., 7.3))
    out[:, 1] += .72 * bell(z, 167., 6.1) * bell(abs(x), 10., 4.4) * front
    outer = ramp(7., 15., abs(x)) * ramp(23., 16., abs(x))
    cap = ramp(157., 163., z) * ramp(182., 172., z) * ramp(5., 13., y)
    out[:, 1] -= (.11 + .58 * bell(z, 174., 5.8)) * cap * bell(abs(x), 6.8, 9.8)
    # Let the curve beneath the armhole turn back to the ribs
    # earlier. Carry the lower edge around the front of the chest.
    out[:, 1] -= 3.23 * outer * bell(z, 173., 7.4) * ramp(6., 16., y)
    out[:, 2] -= 1.66 * outer * bell(z, 164., 7.8) * ramp(6., 14., y)
    curve = 1.49 * bell(z, 168.5, 8.8) - 1.31 * bell(z, 157.8, 4.55)
    out[:, 2] += curve * bell(abs(x), 8.7, 6.6) * ramp(9., 17., y)
    out[:, 0] -= np.sign(x) * .86 * outer * bell(z, 171., 6.9) * ramp(3., 10., y)
    out[:, 1] += .67 * bell(abs(x), 12., 4.3) * bell(z, 160., 3.9) * ramp(5., 15., y)
    out[:, 1] += .91 * bell(x, 0., 9.) * bell(z, 152.8, 5.) * ramp(4., 12., y)
    points[above] = (out - pivot) @ frame.T + pivot


def profile(body, guard):
    """Carry the depth of the hip into each thigh along its own axis.
    Work from one set of coordinates so the two blends meet at the seam."""
    out = Traveler.profile(guard)
    for side in SIDE:
        upper, lower, _ = LEG[side]
        hip = body.s.to[upper]
        leg = body.s.to[lower] - hip
        t = (guard - hip) @ leg / (leg @ leg)
        back = norm(np.cross(norm(leg), [1., 0., 0.]))
        radial = guard - hip - np.outer(t, leg)
        band = ramp(.2, 7., side * guard[:, 0]) * ramp(18., 13., np.linalg.norm(radial, axis=1))
        band *= ramp(.06, .4, t) * ramp(1., .46, t)
        out += np.outer(.18 * (radial @ back) * band, back)
        out[:, 1] -= .58 * band * bell(t, .54, .4)
        out[:, 0] -= side * .42 * band * ramp(2., 10., side * guard[:, 0])
        across = side * radial[:, 0]
        # The outside head of the quadriceps sweeps forward into
        # the tendon. Its inner neighbour turns closer to the knee.
        sweep = bell(across, 4.6 + 5. * (.5 - t), 3.42) * bell(t, .49, .32)
        inner = bell(across, -4.7, 3.36) * bell(t, .73, .165)
        plane = bell(across, 1.5, 2.8) * bell(t, .65, .31)
        out[:, 1] += (.53 * sweep + .41 * inner - .19 * plane) * ramp(3., 8., radial[:, 1]) * ramp(16., 12., abs(across))
    rib_cage(body, out)
    # Bring the turn of the outer thigh up toward the hip. The arms
    # cross this height in the open pose, so limit the change in width
    # as well as height. Leave the fold beneath the seat in place.
    x, y, z = out.copy().T
    side = abs(x)
    outer = ramp(11., 22., side)
    front = ramp(17., 5., side) * ramp(-18., -7., y)
    band = ramp(30., 27., side)
    rise = ramp(66., 108., z) * ramp(139., 108., z) * band
    out[:, 2] += rise * (2.4 * outer + 2. * front)
    sidewall = .98 * bell(z, 121., 13.3) - .43 * bell(z, 91., 14.6)
    out[:, 0] += sidewall * np.sign(x) * outer * band * ramp(66., 76., z)
    # Lift the inseam toward the hip joint. Keep the outer plane long.
    out[:, 2] += 7.16 * bell(side, 0., 10.8) * bell(z, 101., 18.4) * (1. - ramp(-1., -17., y) * ramp(2., 9., side))
    # Ease the line from the lower back to the fullest part
    # of the hip, leaving the fold at the top of the hamstring.
    out[:, 1] += (1.65 * bell(z, 134., 11.5) - .56 * bell(z, 123., 9.2)) * ramp(-4., -14., y)
    out[:, 2] += 2.45 * ramp(19., 5., side) * bell(z, 99., 14.) * ramp(-18., -6., y)
    # Ease the turn over the hip without changing the ankle or knee.
    # The back curves forward a little sooner where it meets the thigh.
    outer_back = ramp(-4., -14., y) * ramp(26., 17., side)
    out[:, 2] += 1.24 * outer_back * bell(z, 102., 13.5)
    out[:, 1] += outer_back * (1.32 * bell(z, 116., 9.5) + .36 * bell(z, 94., 14.)
                                - 1.12 * bell(z, 130., 7.1))
    # Round the outside of the pelvis into the long curve of the thigh.
    # Preserve the centre of the back and the widest point of the hip.
    sx, sy, sz = out.T
    flank = ramp(8., 18., abs(sx)) * ramp(-6., -15., sy) * ramp(28., 23., abs(sx))
    crest = .72 * bell(sz, 122., 6.4) - .29 * bell(sz, 111., 9.)
    out[:, 0] -= np.sign(sx) * flank * crest
    out[:, 1] += .65 * flank * crest
    # Balance the pelvis over the femur. The front and the back move
    # together, returning to the axis of the leg above the kneecap.
    balance = 3.44 * bell(z, 108., 29.8) + 2.05 * bell(z, 114.45, 15.8)
    out[:, 1] += balance * ramp(33., 25., side) * ramp(66., 88., z)
    # Carry the lower ribs down into the abdomen at profile depth.
    along = ramp(3., 11., y) * ramp(18., 9., side)
    out[:, 1] += along * (.12 * bell(z, 128., 11.) + .56 * bell(z, 144., 9.5) - .29 * bell(z, 176., 7.5))
    out[:, 1] -= .38 * bell(z, 110., 13.) * ramp(2., 12., y) * ramp(26., 16., side)
    # Ease the surface from the iliac crest toward the inner thigh.
    groove = bell(z, 119. + 1.16 * (side - 11.), 3.45) * bell(side, 11.8, 7.8)
    out[:, 1] -= .66 * groove * ramp(2., 10., y)
    return out


def soften(guard, faces, band, amount, rounds):
    """Even out small steps, then put back the broad curve so the
    silhouette keeps its fullness. Work only on nearby triangles."""
    keep = (np.cumsum(band) - 1)[faces[band[faces].all(1)]]
    edges = np.concatenate([keep[:, [0, 1]], keep[:, [1, 2]], keep[:, [2, 0]]])
    points = guard[band]
    change = smooth(points, edges, rounds) - points
    change -= .86 * smooth(change, edges, rounds)
    guard[band] += change * amount[band, None]


def forearms(body, guard, faces, step):
    """Ease the elbow without changing the hand or shoulder joins."""
    s = body.s
    for side in SIDE:
        lower = ARM[side][1]
        end = s.to[TWIST[side]]
        axis = end - s.to[lower]
        along = (guard - s.to[lower]) @ norm(axis)
        t = along / np.linalg.norm(axis)
        radial = guard - s.to[lower] - np.outer(t, axis)
        radius = np.linalg.norm(radial, axis=1)
        roll = ramp(-24., -12., along) * ramp(11., 4., along)
        soften(guard, faces, (radius < 15.) & (along > -31.) & (along < 17.),
               roll * ramp(11., 7., radius), round(82 * (.36 / step) ** 2))
        # Smooth the distance from the centre line without shortening
        # the forearm. This keeps rings out of the long turn of the muscle.
        shaft = (radius < 9.) & (t > -.2) & (t < 1.08)
        distance = radius[:, None].copy()
        soften(distance, faces, shaft, ramp(.04, .21, t) * ramp(.95, .77, t), round(29 * (.36 / step) ** 2))
        guard += radial * ((distance[:, 0] - radius) / np.maximum(.1, radius))[:, None]


def soften_back(guard, faces, step):
    """Ease the high hip and the outside of the fold into the thigh."""
    x, y, z = guard.T
    flank = ramp(86., 101., z) * ramp(159., 143., z)
    rear = ramp(2., -7., y) * ramp(0., 9., abs(x))
    crest = ramp(106., 120., z) * ramp(12., 2., y)
    amount = np.maximum(crest, rear) * flank * ramp(29., 22., abs(x))
    band = (z > 71.) & (z < 176.) & (abs(x) < 30.)
    soften(guard, faces, band, amount, round(235 * (.36 / step) ** 2))

    # Ease the fold in front where the obliques pass the hip joint.
    band = (z > 85.) & (z < 140.) & (abs(x) < 31.)
    front = ramp(98., 110., z) * ramp(135., 123., z) * ramp(1., 8., y)
    soften(guard, faces, band, front, round(150 * (.36 / step) ** 2))

    # Blend the collar over the shoulder blade and into the outside
    # of the arm. The elbow and the neck keep their own cross-sections.
    x, y, z = guard.T
    arms = ramp(21., 29., abs(x)) * ramp(137., 153., z)
    upper = np.maximum(ramp(151., 164., z), arms) * ramp(196., 186., z)
    amount = upper * ramp(44., 35., abs(x))
    soften(guard, faces, (z > 128.) & (abs(x) < 50.), amount, round(190 * (.36 / step) ** 2))


def landmarks(guard):
    """Define the shoulder blades, clavicles and obliques after smoothing."""
    x, y, z = guard.T
    side = abs(x)
    blade = bell(side, 9.4 + .16 * (z - 172.), 5.9) * bell(z, 173. - .29 * side, 9.5)
    spine = bell(x, 0., 1.86) * bell(z, 162., 24.)
    border = bell(side, 6.8 + .11 * (z - 172.), 1.9) * bell(z, 171., 6.6)
    y += ramp(-2., -8., y) * (.57 * spine + .38 * border - .81 * blade)
    level = 181.4 + .19 * side
    clavicle = bell(side, 7.5, 7.) * (bell(z, level, 1.19) - .66 * bell(z, level + 1.9, 2.))
    notch = bell(x, 0., 2.2) * bell(z, 182.6, 2.85)
    y += ramp(3., 9., y) * (.53 * clavicle - .54 * notch)
    # Follow the soft edge of the rib cage and the obliques into the waist.
    ridge = bell(side, 6. + .15 * (z - 145.), 3.8) * bell(z, 145., 10.)
    hollow = bell(side, 8.8 + .23 * (z - 142.), 2.25) * bell(z, 144., 12.)
    y += (.53 * ridge - .39 * hollow) * ramp(4., 11., y)
    # Turn the obliques around the pelvis and into the front of the thigh.
    line = bell(z, 117.4 + 1.03 * (side - 11.), 2.15) * bell(side, 10.2, 6.1)
    rim = bell(z, 125.1 + .64 * (side - 11.), 3.05) * bell(side, 13.4, 4.8)
    y += (.32 * rim - .19 * line) * ramp(2., 11., y)


def calves(body, guard):
    """Fit the two heads of the calf about the shin, independent of how
    the leg stands. The inner head descends farther toward the heel."""
    for side in SIDE:
        _, lower, boot = LEG[side]
        knee = body.s.to[lower]
        bone = body.s.to[boot] - knee
        leg = norm(bone)
        front = norm(np.cross([1., 0., 0.], leg))
        out = norm(np.cross(leg, front)) * side
        t = (guard - knee) @ bone / (bone @ bone)
        radial = guard - knee - np.outer(t, bone)
        at = ramp(-.23, -.09, t) * ramp(1., .89, t) * ramp(15., 11., np.linalg.norm(radial, axis=1))
        across, forward = radial @ out, radial @ front
        inside = ramp(4., -4., across)
        rear = ramp(3., -4., forward)
        # Separate the hollow at the knee from the fullness below.
        crease = .43 * bell(t, .037, .105)
        calf = 2.6 * bell(t, .35 + .109 * (inside - .5), .27)
        # Round the surface across the two heads. Their high points
        # remain offset, without a second corner in the side view.
        calf += bell(t, .30 + .056 * (inside - .5), .15) * (1.46 * bell(across, 0., 3.6) - .81)
        # The broadest point on the inside sits below the outside.
        calf += .29 * (inside - .5) * (bell(t, .431, .108) - bell(t, .254, .095))
        tendon = 1.11 * bell(t, .683, .198)
        # Carry the front down more directly, with the volume behind it.
        tibia = .19 * bell(t, .36, .24) * ramp(.02, .18, t)
        # The quadriceps runs into the top of the kneecap. Keep
        # the point of the patella with a shallower hollow above it.
        tibia -= .36 * bell(t, -.088, .065) * ramp(1.5, 5., forward)
        # Maintain depth below the muscle where the ankle meets the heel.
        tibia -= .88 * bell(t, .72, .227)
        depth = rear * (crease - calf - tendon) - (1. - rear) * tibia
        # The upper edge of the heel pad meets a narrower Achilles.
        heel = ramp(-3., -6., forward) * bell(t, 1.135, .053) * ramp(7., 4., abs(across))
        guard += np.outer(depth * at + .54 * heel, front)
        # Spread the lateral crest over a longer span and let the medial
        # curve fall away a little later. Preserve the ankle landmarks.
        outer = .175 * bell(t, .389, .162) - .24 * bell(t, .215, .105)
        inner = .189 * bell(t, .466, .152) - .10 * bell(t, .31, .135)
        sidewall = outer * ramp(1., 5., across) - inner * ramp(-1., -5., across)
        sidewall += Traveler.calf(t, across)
        sidewall += .09 * bell(t, .765, .135) * np.clip(across / 3.5, -1., 1.)
        # Carry the mass of the calf a little outside the shin.
        sidewall += 1.14 * bell(t, .382, .332) * ramp(-.035, .257, t)
        guard += np.outer(sidewall * at, out)
        # Ease the teardrop of the inner quadriceps into the patella.
        kneecap = 1.11 * bell(t, -.019, .077) * bell(across, 0., 3.25)
        vastus = .77 * bell(t, -.148, .117) * bell(across, -3.9, 3.66)
        tendon = .33 * bell(t, .074, .051) * bell(across, 0., 2.62)
        edge = .29 * bell(t, -.01, .099) * bell(abs(across), 3.6, 1.42)
        guard += np.outer((kneecap + vastus - tendon - edge) * ramp(1., 5., forward) * at, front)


def feet(body, guard):
    """Shape each foot above its own sole, independent of the knee bend."""
    for side in SIDE:
        foot = LEG[side][2]
        frame = body.s.turn[foot]
        x, y, z = ((guard - body.s.to[foot]) @ frame).T
        above = z + body.s.at[foot][2]
        near = ramp(11., 7., abs(x)) * ramp(15., 8., above)
        # Fan the metatarsals beyond the arch. Carry the inside ankle
        # into the instep and turn the outside more gently into the ball.
        spread = ramp(4., 14., y)
        guard += np.outer(.235 * spread * near * x, frame[:, 0])
        outer = side * x
        arch = bell(y, 6., 4.1) * ramp(2., -3., outer)
        instep = .52 * arch * ramp(1., 6., above)
        pad = ramp(15., 18., y + .47 * outer)
        # Keep the toes rounded over their pads and let the floor
        # flatten the pads slightly where they take the weight.
        top = (.49 - 1.11 * bell(y, 14.5, 3.85)) * ramp(.95, 2.55, above)
        sole = smin(.85 * above, .30, .1) * ramp(1.45, .4, above)
        # Let the ball roll down into each toe. Trace the extensor
        # tendons back over the instep, fading out before the ankle.
        ball = bell(y + .23 * outer, 17.8, 4.3) * ramp(2.05, 5.1, above)
        guard -= np.outer(.92 * near * ball, frame[:, 1])
        fan = ramp(2., 16., y)
        ridge = sum(bell(outer, -.41 + position * (.44 + .56 * fan), .46)
                    for position in (-2.52, -.31, 1.45, 3.05))
        relief = .165 * ridge * bell(y, 12.8, 5.1) * ramp(2.5, 5.1, above)
        rise = instep + pad * (top - sole) - .84 * ball + relief
        guard += np.outer(near * rise, frame[:, 2])


def folds(body, guard, weights):
    """Distribute a deep bend across the finished surface. Each blend
    conserves the combined weight of its bones and keeps the others fixed."""
    x, _, z = guard.T
    for side in SIDE:
        arm = ARM[side][0]
        shoulder = body.s.to[arm]
        outer = x * side
        band = ramp(3., 12., outer) * ramp(29., 19., outer) * ramp(152., 165., z) * ramp(186., 174., z)
        share = ramp(-17., 17., outer - abs(shoulder[0]) + .5 * (z - shoulder[2]) + 4.)
        shift = .4 * band * (share * (weights[arm] + weights['Chest']) - weights[arm])
        weights[arm] += shift
        weights['Chest'] -= shift

        thigh, shin, foot = LEG[side]
        hip, knee, ankle = (body.s.to[key] for key in (thigh, shin, foot))
        down = norm(norm(knee - hip) + norm(ankle - knee))
        # Keep the patella close to the thigh. Let the shin take up
        # the bend gradually so it stays full just below the joint.
        front = norm(np.cross([1., 0., 0.], down))
        along = (guard - knee) @ down
        back = ramp(5., -5., (guard - knee) @ front)
        span = road.knee_span(side, along, back)
        share = ramp(-span, span, along)
        band = ramp(46., 35., np.linalg.norm(guard - knee, axis=1))
        both = weights[thigh] + weights[shin]
        weights[shin] = (1. - band) * weights[shin] + band * both * share
        weights[thigh] = (1. - band) * weights[thigh] + band * both * (1. - share)

    # Blend through the middle as the legs pass one another. A hard split
    # at the inner seam pinches the skin just below the pelvis.
    thighs = [LEG[side][0] for side in SIDE]
    total = weights['Pelvis'] + weights[thighs[0]] + weights[thighs[1]]
    band = .75 * ramp(136., 114., z) * ramp(73., 90., z) * ramp(35., 26., abs(x))
    share = ramp(122., 78., z)
    for side in SIDE:
        key = LEG[side][0]
        weights[key] = (1. - band) * weights[key] + band * total * share * ramp(-12., 12., side * x)
    weights['Pelvis'] = (1. - band) * weights['Pelvis'] + band * total * (1. - share)


def stride(guard, weights):
    """Carry a long stride over the back of the thigh. Measure on the
    finished contour, after rounding the hip, to keep the inner fold."""
    x, y, z = guard.T
    back = ramp(2., 11., abs(x)) * ramp(25., 18., abs(x)) * ramp(-5., -15., y)
    band = back * ramp(75., 91., z) * ramp(127., 111., z)
    share = ramp(138., 72., z)
    pelvis = weights['Pelvis']
    total = pelvis + sum(weights[LEG[side][0]] for side in SIDE)
    for side in SIDE:
        thigh = weights[LEG[side][0]]
        move = band * (total * share * ramp(-12., 12., side * x) - thigh)
        pelvis -= move
        thigh += move


def upper_thigh(guard):
    """Round the underside of the hip after assigning the stride weights."""
    x, y, z = guard.T
    below = 118.25 - z
    # Keep the inner fold short. Over the outer thigh carry the same
    # depth farther down before easing back into the leg.
    outer = ramp(4., 11., abs(x))
    taper = ramp(0., 11., below) * ramp(22. + 6. * outer, 11. + 8. * outer, below)
    y -= .71 * taper * ramp(22., 14., abs(x)) * ramp(7., 17., -y)
    # Round each side of the pelvis into the hamstring. Keep the
    # turn of the fold short on the inside and soft across the side.
    band = ramp(-6., -15., y)
    saddle = bell(x, 0., 3.99) * bell(z, 114., 12.)
    end = 103.55 + .032 * (abs(x) - 11.) ** 2
    fold = bell(abs(x), 10., 8.2) * bell(z, end, 2.9)
    y += band * (1.96 * saddle + 1.13 * fold)


def paint(body, form, v, guard, normals, detail):
    """Glaze in the cast coordinates. The colour follows the surface through a turn."""
    x, y, z = form.spine(v).T
    base, light = (pigment(c) for c in body.size['skin'][0])
    warm = pigment(0xd6876c)
    front, back = ramp(1.4, 7.1, y), ramp(-1., -5., y)
    tint = np.clip(.24 + .17 * normals[:, 1] + .09 * normals[:, 2], 0., 1.)
    dye = base + (light - base) * tint[:, None]

    def glaze(to, strength):
        dye[:] += np.clip(strength, 0., 1.)[:, None] * (to - dye)

    neck = guard[:, 2]
    glaze(warm, .38 * bell(neck, 194.7, 5.) + .14 * bell(neck, 188., 4.) * ramp(0., 5., abs(guard[:, 0])))
    glaze(warm, .22 * front * bell(z, 148.3 + .16 * abs(x), 1.02) * bell(abs(x), 5.8, 5.0))
    glaze(light, .70 * front * bell(z, 149.5 + .16 * abs(x), .68) * bell(abs(x), 5.6, 4.6))
    glaze(warm, .19 * back * bell(x, 0., 1.12) * bell(z, 130., 21.))
    glaze(warm, .18 * front * bell(x, 0., .83) * bell(z, 121., 6.))
    warmth, shade, ridge = detail
    glaze(warm, warmth)
    glaze(pigment(0xb36c51), shade)
    glaze(light, ridge)
    for side in SIDE:
        elbow = np.linalg.norm(v - body.s.elbow[side], axis=1)
        glaze(warm, .21 * bell(elbow, 0., 6.5))
        leg = (v - body.s.knee[side]) @ body.s.shin[side].frame
        glaze(warm, .23 * bell(leg[:, 0], 0., 5.) * bell(leg[:, 2], .7, 5.4) * ramp(-3., 3., leg[:, 1]))
        foot = form.ground(side, v)
        toes = ramp(11., 16., foot[:, 1]) * ramp(6., 4., abs(foot[:, 0])) * ramp(7., 4., foot[:, 2])
        glaze(warm, .25 * toes + .16 * bell(np.linalg.norm(v - body.s.ankle[side], axis=1), 0., 5.))
        # Meet the same ring of paint as the articulated hand, even when the wrist rolls.
        hand = body.hands[side]
        local = hand.around(v)
        tone, end = body.wrist_paint(hand, local)
        glaze(tone, end * ramp(9., 5., np.linalg.norm(local[:, :2], axis=1)))
    return np.clip(dye, 0., 1.)


def aspen(hero, step=.36):
    """Fit the underlying body of a road.Body without changing the dressed mesh."""
    if hero.name != 'Aspen':
        raise ValueError('Use the matching hero for this fitting')
    body = undress(hero)
    s = body.s
    form = Traveler(None, s)
    v, patches = carve(lambda p: join(body, form, p), [-67, -60, -9], [68, 66, 180], step, adapt=0, settle=1)
    faces = np.array([(f[0], f[j], f[j + 1]) for f in patches for j in range(1, len(f) - 1)], np.int32)
    edges = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    bind = join(body, form, v, True)
    guard = body.grow(v, bind)
    raw = guard.copy()
    for side, tag in SIDE.items():
        arm = bind['Elbow' + tag][:, None]
        eased = road.taper(guard, s.to[ARM[side][1]], s.to[TWIST[side]])
        guard += (eased - guard) * arm
    weights = skin_weights(body, v, bind, guard, edges, step)
    relaxed = smooth(guard, edges, 16, .46)
    guard = smooth(guard, edges, 5, .43)
    x, y, z = v.T
    shoulders = ramp(4., 15., abs(x)) * ramp(118., 134., z) * ramp(164., 154., z)
    guard += (relaxed - guard) * shoulders[:, None]
    abdomen(form, v, guard)
    for side in SIDE:
        upper, lower, _ = ARM[side]
        elbow, wrist = s.to[lower], s.to[TWIST[side]]
        down = norm(norm(elbow - s.to[upper]) + norm(wrist - elbow))
        along = (guard - elbow) @ down
        radial = guard - elbow - np.outer(along, down)
        distance = np.linalg.norm(radial, axis=1)
        ease = .62 * ramp(8., 3.2, abs(along)) * ramp(8.2, 6.6, distance) * ramp(3.7, 5.1, distance)
        guard += radial * (ease * (3.84 / np.maximum(.1, distance) - 1.))[:, None]
    toes = ramp(10., 3., z) * ramp(10., 14., y)
    guard += (raw - guard) * (.61 * toes[:, None])
    fit_limbs(body, guard)
    # Ease the top of the arm into the line of the collar.
    curved = smooth(guard, edges, 17, .46)
    span = np.minimum(*(np.linalg.norm(guard - s.to[ARM[side][0]], axis=1) for side in SIDE))
    guard += (curved - guard) * (ramp(20., 9., span) * ramp(7., 14., abs(guard[:, 0])))[:, None]
    # Keep the small folds out of the relaxation pass. The shirt bridges them.
    v, guard, faces, weights = refine_navel(form, v, guard, faces, weights, step)
    depth, warmth, shade, light = form.navel(form.spine(v))
    guard -= np.outer(depth, s.chest.frame[:, 1]) * 1.18
    silhouette(body, guard)
    folds(body, guard, weights)
    guard = profile(body, guard)
    guard = Traveler.shoulders(guard)
    soften_back(guard, faces, step)
    # Ease the shallow oblique folds toward the navel.
    x, y, z = guard.T
    front = ramp(138., 145., z) * ramp(162., 154., z) * ramp(19., 14., abs(x))
    soften(guard, faces, (z > 130.) & (z < 172.) & (abs(x) < 25.),
           front * ramp(4., 14., y) * ramp(0., 5., abs(x)), round(52 * (.36 / step) ** 2))
    forearms(body, guard, faces, step)
    landmarks(guard)
    stride(guard, weights)
    upper_thigh(guard)
    calves(body, guard)
    feet(body, guard)
    # Ease the contours below the thigh while keeping the patella and ankle.
    lower = ramp(13., 30., z) * ramp(99., 85., z)
    soften(guard, faces, (z > 8.) & (z < 108.), lower, round(102 * (.36 / step) ** 2))
    normals = road.normals(guard, faces.tolist())
    for side in SIDE:
        body.wrist_band(side, guard, normals)
    points, shading = body.rest(guard, normals, weights)
    for side in SIDE:
        bones = LEG[side]
        share = road.knee_support(s, side, points, weights[bones[1]])
        for parent, child in zip(bones[:2], road.FOLD[side]):
            weights[child] = weights[parent] * share
            weights[parent] -= weights[child]
    dye = paint(body, form, v, guard, normals, (warmth, shade, light))
    return Surface(points, shading, faces, dye, weights, v, guard)

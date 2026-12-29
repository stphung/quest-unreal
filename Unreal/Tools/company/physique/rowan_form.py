"""Rowan's fitting form, in the same bones and centimeters as his guard.

Cast with clear space under the arms and between the legs. The shoulders
and hips still start at their rig pivots. Bring the surface back to the bind
pose with the same weights that will move it. Only the dressed figure is
sent to the game.
"""
from copy import copy, deepcopy

import numpy as np

from .. import road
from ..anatomy import Limb, SIDE
from ..figure import pigment
from ..forge import arr, carve, egg, norm, ramp, smax, smin
from ..road import ARM, BICEP, LEG, TWIST, between
from .rowan import Rowan


ROLL_SECTIONS = 8  # Anatomy::Skin::Sections


def roll_bones(side):
    """The interior roll joints between the elbow and the wrist in ArmHarness."""
    return tuple(f'ForearmRoll{"R" if side < 0 else "L"}{i}' for i in range(1, ROLL_SECTIONS))


def roll_joints(s):
    """Return the additional forearm joints in the hero's coordinates."""
    for side, (_, elbow, _) in ARM.items():
        tip = tuple(road.swap(s.at[TWIST[side]]).tolist())
        for name in roll_bones(side):
            yield name, tuple(road.swap(s.at[name]).tolist()), tip, elbow


def roll_frames(s):
    """Match Skin::Forearm for the open sculpt and the folded guard."""
    for side, (_, elbow, _) in ARM.items():
        wrist = TWIST[side]
        axis = norm(s.to[wrist] - s.to[elbow])
        rotation = s.turn[wrist] @ s.turn[elbow].T
        skew = rotation - rotation.T
        sine = axis @ skew[[2, 0, 1], [1, 2, 0]]
        angle = np.arctan2(sine, np.trace(rotation) - 1.)
        for i, name in enumerate(roll_bones(side), 1):
            part = i / ROLL_SECTIONS
            for positions in (s.at, s.to):
                positions[name] = positions[elbow] + (positions[wrist] - positions[elbow]) * part
            s.turn[name] = road.spin(axis * (angle * part)) @ s.turn[elbow]


def roll_weights(weights):
    """Distribute twist without reducing the influence of the elbow or the hand."""
    for side, (_, elbow, _) in ARM.items():
        wrist = TWIST[side]
        total = weights[elbow] + weights[wrist]
        along = ROLL_SECTIONS * weights[wrist] / np.maximum(total, 1.e-12)
        distance = abs(along[:, None] - np.arange(ROLL_SECTIONS + 1))
        blend = np.maximum(0., 1. - distance)
        # Round each corner of the linear weights into a quadratic spline.
        # Share equally with either neighbor to keep the same center and
        # total weight. Leave the two endpoints pinned to their joints.
        share = .5 * np.maximum(0., .5 - distance[:, 1:-1]) ** 2
        blend[:, :-2] += share
        blend[:, 2:] += share
        blend[:, 1:-1] -= 2. * share
        for name, part in zip((elbow, *roll_bones(side), wrist), blend.T):
            weights[name] = total * part


def opened(guard):
    """Open the hero's joints and the shorter limbs of the company together."""
    s = deepcopy(guard)

    def aim(joint, end, way):
        along = s.at[end] - s.at[joint]
        turn = between(s.turn[joint] @ along, way) @ s.turn[joint]
        s.turn[joint] = turn
        s.to[end] = s.to[joint] + turn @ along

    for side in SIDE:
        arm, fore, _ = ARM[side]
        hip, knee, ankle = LEG[side]
        roll, wrist = BICEP[side], TWIST[side]
        upper, lower = norm(arr(side * .51, -.06, -1.)), norm(arr(side * .31, .43, -1.))
        aim(arm, fore, upper)
        s.turn[roll] = s.turn[arm]
        s.to[roll] = s.to[arm] + s.turn[arm] @ (s.at[roll] - s.at[arm])
        aim(fore, wrist, lower)
        bend = s.turn[wrist] @ (s.at[wrist] - s.at[fore])
        s.turn[wrist] = between(bend, lower) @ s.turn[wrist]
        s.elbow[side] = s.shoulder[side] + upper * 30.2
        s.wrist[side] = s.elbow[side] + lower * 26.6
        s.upper[side] = Limb(s.shoulder[side], s.elbow[side], (0, 1, .05), side)
        s.fore[side] = Limb(s.elbow[side], s.wrist[side], (0, 1, .45), side)
        thigh, shin = norm(arr(side * .062, .066, -1)), norm(arr(side * .026, -.078, -1))
        aim(hip, knee, thigh)
        aim(knee, ankle, shin)
        s.knee[side] = s.hip[side] + thigh * 44.6
        s.ankle[side] = s.knee[side] + shin * ((9.5 - s.knee[side][2]) / shin[2])
        s.thigh[side] = Limb(s.hip[side], s.knee[side], (side * .07, 1, 0), side)
        s.shin[side] = Limb(s.knee[side], s.ankle[side], (side * .034, 1, 0), side)
    roll_frames(s)
    return s


def measures(body):
    """Surface landmarks, independent of a tunic's flare or the size of a rolled sleeve."""
    form = copy(body)
    form.s = s = opened(body.s)
    form.size = dict(body.size, foot=(1.18, 1.16, 1.355))
    form.loose = form.bare = False
    head = s.at['Head'][2]
    shoulder = (s.at['SwordArm'][2] + s.at['GuardArm'][2]) * .5
    form.rise = np.array([(78, 92), (98, s.at['RearThigh'][2]), *body.size['rise'],
                          (150.5, shoulder), (164, head), (174, head + 12.)], float).T
    # Cross sections from the pelvis through the ribs and the root of the neck.
    z = np.array([80, 94, 99, 106, 114, 120, 126, 132, 140, 146, 151, 156, 161, 168])
    form.span = z, (1., 1.02, 1.04, 1.038, 1.016, 1.03, 1.044, 1.052, 1.044, 1.027, 1.015, 1., 1., 1.)
    form.depth = z, (.98, .99, .99, .976, .947, .94, .926, .906, .88, .881, .904, .95, .98, 1.)
    form.centre = z, np.zeros(len(z))
    form.lead = z, (0., .05, -.6, -.62, -.93, -.92, -.92, -1.1, -1.45, -.38, .74, 2.79, 5.2, 7.1)
    form.lag = {}
    form.lag = {k: s.at[ARM[k][0]] - form.trunk(s.shoulder[k][None])[0] for k in SIDE}
    form.girths = {}
    # Multipliers of the anatomical forms at tenths of the bone. Keep the
    # knee narrow, the calf high and the forearm full just below the elbow.
    for name, deep, row in (
        ('Bicep', 1.01, [1.22, 1.22, 1.186, 1.155, 1.108, 1.087, 1.08, 1.096, 1.116, 1.15, 1.15]),
        ('Leg', 1.04, [1.13, 1.165, 1.17, 1.18, 1.19, 1.18, 1.175, 1.15, 1.118, 1.10, 1.06]),
        ('Shin', 1.02, [1.08, 1.07, 1.07, 1.07, 1.075, 1.1, 1.12, 1.12, 1.10, 1.095, 1.09]),
        ('Elbow', 1., [1.20, 1.19, 1.17, 1.15, 1.14, 1.14, 1.12, 1.11, 1.1, 1.1, 1.1])):
        t = np.linspace(0, 1, len(row))
        for side in SIDE:
            form.girths[name, side] = t, row, np.asarray(row) * deep, 0 * t, 0 * t
    return form


def upper(sculpt, side, p, local):
    cap = egg(local, (1.5, 0., 2.3), (7.4, 7.7, 9.4))
    belly = egg(local, (.25, .2, 14.6), (5.9, 6.9, 14.2))
    return smin(sculpt.upper(side, p), smin(cap, belly, 3.2), 2.6)


def cast(s, sculpt):
    """Join the forms before weighting them. No separate shoulder or hip caps."""
    def shape(p):
        x, z = np.abs(p[:, 0]), p[:, 2]
        d = np.full(len(p), 42., p.dtype)
        core = (z > 74) & (x < 34.)
        d[core] = sculpt.torso(p[core])
        for side in SIDE:
            near = p[:, 0] * side
            high = (z > 105) & (near > 8.)
            q = p[high]
            if len(q):
                plane = s.upper[side](q)
                u = upper(sculpt, side, q, plane)
                along = plane[:, 2] - s.upper[side].long
                u = smax(u + 1.15 * ramp(-8., 1., along), along - .05, 1.1)
                d[high] = smin(d[high], u, 4.25)
            low = (z < 116) & (near > -9.)
            q = p[low]
            if len(q):
                thigh, calf = s.thigh[side](q), s.shin[side](q)
                leg = smin(sculpt.leg(side, q), egg(thigh, (0, -.1, 15), (8.25, 8.9, 22.8)), 2.7)
                leg = smin(leg, egg(thigh, (.4, -.2, 28), (7.1, 7.2, 13.7)), 2.3)
                leg = smin(leg, egg(calf, (0, -2., 12.4), (6.85, 6.1, 13.6)), 2.5)
                leg = smin(leg, egg(calf, (0, -.3, 0), (6.15, 5.9, 9.2)), 1.95)
                foot = q[:, 2] < 24.
                if foot.any():
                    leg[foot] = smin(leg[foot], sculpt.foot(side, q[foot]), 2.5)
                d[low] = smin(d[low], leg, 4.15)
        # Keep a smooth pelvis. Separate the legs up to the trouser rise.
        seat = (z > 67) & (z < 117) & (x < 26)
        d[seat] = smin(d[seat], egg(p[seat], (0, -.7, 95.7), (17.3, 13.45, 13.4)), 4.8)
        opening = smax(x - 1.55 - (94. - z) * .104, z - 93.9, 2.7)
        return smax(smax(d, -opening, 2.65), z - 166., 2.4)

    return carve(shape, (-54, -33, -4), (54, 39, 171), .52, .021, settle=1)


def bind(s, sculpt, v):
    """Weight the skin by the planes of the folds and the volumes either side."""
    x, y, z = v.T
    front, outer = ramp(-6., 7., y), ramp(1., 14., abs(x))
    leg = ramp(104. + outer * 3.2 - front * 2.7, 83. + outer * 4.7 - front * 2., z)
    chest = 1. - leg
    thorax = sculpt.torso(v)
    shares = {}
    for side, tag in SIDE.items():
        # Allow a long blend over the shoulder, narrowing to the pit. Skin
        # down the ribs stays with the trunk when the arm swings forward.
        arm = s.upper[side]
        q = arm(v)
        t, radius = q[:, 2], np.linalg.norm(q[:, :2], axis=1)
        wide = 3.4 + 8.5 * ramp(16., -1., t)
        blend = ramp(-wide, wide, thorax - upper(sculpt, side, v, q))
        shaft = ramp(10., 21., t) * ramp(12., 8.4, radius)
        w = (blend + (1. - blend) * shaft) * ramp(11., 17., x * side) * ramp(107., 120., z)
        w *= ramp(15.8, 10., radius)
        elbow = ramp(-5., 5., (v - arm.b) @ norm(arm.z + s.fore[side].z))
        shares['Bicep' + tag] = chest * w * (1. - elbow)
        shares['Elbow' + tag] = chest * w * elbow
        chest *= 1. - w
        # More travel over the kneecap than in the hollow behind it.
        thigh, shin = s.thigh[side], s.shin[side]
        along = (v - shin.a) @ norm(thigh.z + shin.z)
        width = 8. + 3. * ramp(2., -4., shin(v)[:, 1])
        calf = ramp(-width, width, along)
        foot = ramp(20., 8., z)
        w = leg * ramp(-4., 4., x * side)
        shares['Leg' + tag + 'Foot'] = w * foot
        shares['Leg' + tag + 'Shin'] = w * calf * (1. - foot)
        shares['Leg' + tag] = w * (1. - calf) * (1. - foot)
    shares['Body'] = chest
    return shares


def bell(x, at, width):
    return np.exp(-((x - at) / width) ** 2)


def landmarks(p, s):
    """Shallow planes in the open pose. Ahead is +Y."""
    x, y, z = p.T.copy()
    a = abs(x)
    front, back = ramp(2., 11., y), ramp(-2., -9., y)
    # The collarbone curves twice from the sternal notch to the shoulder.
    level = 194.8 + 1.8 * np.sin((a - 2.) * .17) - .045 * a
    ends = ramp(.5, 3., a) * ramp(24., 17., a)
    collar = ends * (.69 * bell(z, level, 1.6) - .34 * bell(z, level - 2.3, 1.9))
    notch = -.56 * bell(x, 0., 1.8) * bell(z, 195., 2.4)
    tendon = .4 * bell(a, 2.8 + .33 * (z - 195.), 1.3) * bell(z, 201., 5.3)
    p[:, 1] += front * (collar + notch + tendon)
    p[:, 2] += .44 * bell(a, 11., 6.) * bell(z, 200., 4.9) * bell(y, 1., 7.)
    # Fan of the chest, sternum and the lower edge above the ribs.
    plate = bell(a, 10., 7.8) * bell(z, 182.4, 7.5)
    arch = 170.1 - 4. * bell(a, 11., 8.)
    line = 174.2 + .20 * np.maximum(a - 10., 0.)
    border = bell(a, 11.25, 9.1) * (.62 * bell(z, line + 3.8, 4.5) - .68 * bell(z, line, 1.65))
    p[:, 1] += front * (.71 * plate + border - .8 * bell(a, 0., 1.44) * bell(z, 181., 9.) -
                        .49 * bell(a, 10.5, 8.) * bell(z, arch + 5., 1.54))
    # Obliques and the rim of the pelvis. Keep the central plane smooth.
    cheek = bell(a, 5., 4.3) * bell(z, 155., 14.)
    ridge = bell(z, 163. - a * .43, 5.4) * bell(a, 11., 7.)
    flank = bell(a, 14.5, 4.) * bell(z, 149., 10.)
    p[:, 1] += front * (.95 * cheek + .31 * ridge + .25 * flank - .18 * bell(a, 0., 1.14) * bell(z, 154., 16.))
    for level in (149., 155., 161.):
        p[:, 1] -= .245 * front * bell(z, level + .046 * a, 1.24) * bell(a, 5., 4.9)
    p[:, 0] += np.sign(x) * .51 * (bell(z, 140.2 + .08 * y, 3.6) * bell(a, 18., 4.) -
                                   bell(a, 18.8, 4.) * bell(z, 136., 6.))
    p[:, 1] += .33 * bell(a, 13.5, 3.9) * bell(z, 138.2, 3.5) * front
    # Thoracic furrow and scapulae. Soften the fold below the rear deltoid.
    spine = bell(x, 0., 1.65) * bell(z, 168., 28.)
    blade = bell(a, 12., 6.1) * bell(z, 184. + (a - 10.) * .49, 6.)
    erector = bell(a, 4.1, 3.4) * bell(z, 150., 17.)
    p[:, 1] += back * (.93 * spine - 1.14 * blade - .56 * erector)
    p[:, 0] -= np.sign(x) * bell(a, 21., 4.9) * bell(z, 163., 9.2) * bell(y, -6., 8.) * .84
    # Kneecap, tibial ridge and calf in the frame of each knee.
    for side, (_, knee, _) in LEG.items():
        r, u, t = ((p - s.to[knee]) * (side, 1, -1)).T
        mask = bell(r, 0., 8.5) * ramp(2., 5.3, u)
        p[:, 1] += mask * (.73 * bell(r, -.25, 3.9) * bell(t, -1.3, 4.2) -
                           .16 * bell(r, 0., 5.1) * bell(t, 3.5, 1.4) +
                           .32 * bell(r, -.85, 1.8) * bell(t, 15., 10.))
        p[:, 1] += ramp(.5, 6., u) * .4 * bell(r, -4.6, 3.1) * bell(t, -9., 6.3)
        p[:, 1] += ramp(-1., -6., u) * (.33 * bell(r, 0., 4.7) * bell(t, -.25, 2.2) -
                                        .43 * bell(r, -2.8, 3.7) * bell(t, 16.5, 8.))
        p[:, 0] += side * .35 * bell(r, 4.4, 2.9) * bell(t, -29., 11.)
    return p


def throat(p):
    """Carry the neckline under the jaw in a continuous sweep from the clavicles."""
    x, y, z = p.T.copy()
    axial = ramp(196., 206., z) * ramp(18., 10., abs(x))
    depth = np.interp(z, [196., 200., 204., 208., 210., 212.4], [4.6, 5.2, 4.55, 4.4, 5.1, 6.])
    high = z + 6.1 * ramp(202., 212.5, z)
    h = (196., 200., 203., 205., 208., 211., 214., 218.5)
    front = np.interp(high, h, [18.2, 16.4, 14.7, 14.5, 15.5, 16.7, 17.6, 16.6])
    back = np.interp(high, h, [-9., -5., -2.8, -1.9, -.7, .36, 1.42, 4.2])
    wide = np.interp(high, h, [15., 11.8, 9.5, 8.8, 8.15, 8., 7.44, 5.7])
    # Only adjust the sides of the shaft. Let its closed end taper away
    # inside the head instead of pulling the pole out to a full radius.
    radius = np.sqrt(x*x + (y - depth)**2)
    w = axial * ramp(1., 5., radius)
    a = np.arctan2(x, y - depth)
    prominence = .47 * bell(high, 206.5, 2.15) * bell(a, 0., .35)
    tendon = .53 * bell(abs(a), .44 + .055 * (high - 200.), .24) * bell(high, 205., 7.)
    p[:, 0] += w * ((wide + tendon) * np.sin(a) - x)
    p[:, 1] += w * ((front + back) / 2 + (.5 * (front - back) + prominence + tendon) * np.cos(a) - y)
    p[:, 1] += (axial - w) * ((front + back) / 2 - depth)
    p[:, 2] = high
    return p


def triangles(faces):
    return np.array([(f[0], a, b) for f in faces for a, b in zip(f[1:-1], f[2:])], np.int32)


def soften(v, faces, amount, steps):
    """Ease over short edges first. Leave the narrow shapes of the toes alone."""
    a, b, c = faces.T
    i, j = np.concatenate([a, b, c, b, c, a]), np.concatenate([b, c, a, a, b, c])
    w = 1. / np.maximum(.3, np.linalg.norm(v[i] - v[j], axis=1))
    count = np.maximum(1.e-6, np.bincount(i, w, minlength=len(v)))
    p = v.astype(float)
    for _ in range(steps):
        mean = np.stack([np.bincount(i, q[j] * w, minlength=len(v)) for q in p.T], 1) / count[:, None]
        p += (mean - p) * amount[:, None]
    return p


def form(body):
    s = body.s
    sculpt = Rowan(None, s)
    v, faces = cast(s, sculpt)
    shares = bind(s, sculpt, v)
    p = body.grow(v, shares)
    weights = body.skin('form', v, shares, p)
    top = s.at['Head'][2]
    neck = ramp(top - 18., top - 6., p[:, 2]) * ramp(16., 8., abs(p[:, 0]))
    for w in weights.values():
        w *= 1. - neck
    high = ramp(top - 6., top + 4., p[:, 2])
    weights['Neck'] = neck * (1. - high)
    weights['Head'] = neck * high
    tri = triangles(faces)
    p = soften(p, tri, .21 + .47 * ramp(6., 17., v[:, 2]), 3)
    p = throat(landmarks(p, s))
    p = road.iron(p, faces, np.ones(len(v), bool), sharp=-1., step=.22)
    return p, tri, weights


def posed(s, v, weights):
    """From the bind pose to any of the fitted stances of this skeleton."""
    result = np.zeros_like(v, dtype=float)
    for bone, w in weights.items():
        bone = bone.replace('Toe', 'Foot')
        p = (v - s.at[bone]) @ s.turn[bone].T + s.to[bone] if bone in s.turn else v
        result += p * w[:, None]
    return result


def tint(p, normal):
    """Rowan's palette in linear light. Leave lighting to the material."""
    def mix(a, b, fraction):
        return pigment(a) + (pigment(b) - pigment(a)) * fraction[:, None]

    x, _, z = p.T
    rgb = mix(0xc37a54, 0xe09a68, .38 + .14 * normal[:, 2] + .095 * normal[:, 1])
    knee = bell(z, 65., 7.) * ramp(0., .86, normal[:, 1])
    elbow = bell(z, 154., 7.) * ramp(18., 24., abs(x))
    ankle = bell(z, 14., 6.)
    shoulder = bell(z, 193., 10.) * ramp(11., 29., abs(x))
    warm = .17 * knee + .13 * elbow + .11 * shoulder + .08 * ankle
    rgb += (pigment(0xb35838) - rgb) * warm[:, None]
    throat = mix(0xaa5f45, 0xd98e60, .47 + .29 * normal[:, 1])
    return rgb + (throat - rgb) * ramp(172., 209., z)[:, None]

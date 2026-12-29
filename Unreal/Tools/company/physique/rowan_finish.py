"""Anatomical planes and movement of Rowan’s fitting surface, in centimeters.

All landmarks are placed once in the open pose. Keep the weights of the
wrist and hand, which must meet the separate hand mesh even when he bends
the elbow or turns a weapon. Geometry and paint travel with the same skin.
"""
import numpy as np
from mathutils.kdtree import KDTree

from .. import road
from ..forge import norm, ramp
from ..road import ARM, BICEP, LEG, TWIST
from .rowan_form import bell, soften, tint


def arm_share(weights, upper=False):
    names = ((arm, BICEP[side]) if upper else (arm, BICEP[side], fore, TWIST[side])
             for side, (arm, fore, _) in ARM.items())
    return sum(weights[name] for parts in names for name in parts)


def relax(p, faces, weights, amount, steps, reach=.18, rate=.84):
    """Diffuse influences along the skin. Never carry a weight across a gap."""
    first, next_ = faces.ravel(), faces[:, [1, 2, 0]].ravel()
    keep = amount[first] > 1.e-10
    first, next_ = first[keep], next_[keep]
    edge = 1. / np.maximum(reach, np.linalg.norm(p[first] - p[next_], axis=1))
    total = np.bincount(first, edge, minlength=len(p))
    active = np.flatnonzero(total > 0.)
    use = rate * amount[active]
    factor = edge / total[first]
    dest = np.searchsorted(active, first)
    for value in weights.values():
        if not value[active].any():
            continue
        for _ in range(steps):
            mean = np.bincount(dest, factor * value[next_], minlength=len(active))
            value[active] += use * (mean - value[active])


def even(p, faces, steps=9):
    """Keep a positive projected area through the narrow folds near the joints."""
    for _ in range(steps):
        normal = road.unit(road.normals(p, faces)[faces].sum(1))
        a, b, c = p[faces.T]
        edges = np.array([b - c, c - a, a - b])
        area = (np.cross(b - a, c - a) * normal).sum(1)
        short = .15 * np.sum(edges * edges, (0, 2)) / np.sqrt(12.) - area
        thin = short > 0.
        if not thin.any():
            break
        f = faces[thin]
        grad = np.cross(edges[:, thin], normal[thin])
        move = grad * (.81 * short[thin] / np.maximum(1.e-9, np.sum(grad * grad, (0, 2))))[None, :, None]
        offsets = [np.bincount(f.T.ravel(), col.ravel(), minlength=len(p)) for col in move.transpose(2, 0, 1)]
        p += np.stack(offsets, 1) / np.maximum(1, np.bincount(f.ravel(), minlength=len(p)))[:, None]
    return p


def shoulders(s, p, t, w):
    """Carry the clavicle out to the deltoid. Leave a hollow above each elbow."""
    x, y, z = p.T.copy()
    a = abs(x)
    arm = arm_share(w, upper=True)
    p[:, 1] += bell(a, 15., 5.3) * bell(z, 196., 4.3) * ramp(3., 12., y)
    p[:, 2] += .31 * bell(a, 17., 8.) * bell(z, 199., 6.) * ramp(-12., -3., y)
    flank = bell(a, 21., 4.8) * bell(z, 165.5, 12.4) * bell(y, 1., 10.2)
    p[:, 0] -= 2.9 * np.sign(x) * flank * (1. - ramp(.07, .63, arm))
    for side, (top, fore, _) in ARM.items():
        base = s.to[top]
        axis = norm(s.to[fore] - base)
        cross = side * norm(np.cross(axis, [0, 1, 0]))
        down, out = (p - base) @ axis, (p - base) @ cross
        inside = ramp(16., 22., x * side) * bell(down, 23., 10.5) * ramp(-1., -6., out) * ramp(.1, .84, arm)
        p += np.outer(2.35 * inside, cross)
        shoulder = ramp(5., 16., side * x) * ramp(37., 26., side * x) * bell(z, 195., 8.9)
        pit = ramp(14., 22., side * x) * ramp(36., 24., side * x) * bell(z, 174., 10.4)
        p = soften(p, t, .7 * shoulder + .37 * pit, 6)

    x, y, z = p.T.copy()
    a = abs(x)
    region = ramp(128., 158., z) * ramp(6., 19., a) * ramp(49., 39., a)
    region *= 1. - .7 * ramp(24., 44., a) * ramp(172., 156., z)
    relax(p, t, w, region, 92, .5, .785)
    arm = arm_share(w, upper=True)
    inner = bell(a, 24., 6.) * bell(y, 0., 10.7) * bell(z, 165., 10.)
    area = bell(a, 25., 8.5) * bell(y, 2., 12.) * bell(z, 165., 11.)
    p[:, 0] += 1.8 * np.sign(x) * inner * (2. * arm - 1.)
    p[:, 2] += .65 * area * (1. - ramp(.25, .9, arm))
    p[:, 1] -= .57 * area * (arm - .5) * np.sign(y)
    p = soften(p, t, .74 * area, 16)
    for top, fore, _ in ARM.values():
        axis = norm(s.to[fore] - s.to[top])
        offset = p - s.to[fore]
        along = offset @ axis
        radius = np.linalg.norm(offset - np.outer(along, axis), axis=1)
        bend = ramp(12., 8., radius) * ramp(-13., -7., along) * ramp(6., .5, along)
        p = soften(p, t, .64 * bend, 11)
    x, _, z = p.T
    elbow = ramp(25., 36., abs(x)) * ramp(49., 43., abs(x)) * bell(z, 157., 6.)
    relax(p, t, w, elbow, 48, .12, .83)
    return p


def mass(s, p, t, w):
    """Lay in the rib cage and the planes around the long bones."""
    x, y, z = p.T.copy()
    a = abs(x)
    arm = arm_share(w)
    trunk = 1. - ramp(.04, .69, arm)
    front = ramp(2., 9., y) * trunk
    back = ramp(1., -8., y) * trunk
    chest = bell(a, 11., 9.5) * bell(z, 181., 8.)
    line = 174.8 + .14 * np.maximum(a - 9., 0.)
    lip = bell(a, 11., 9.8) * bell(z, line, 1.42)
    under = ramp(1., 5., a) * ramp(24., 17., a) * bell(z, line + 3.1, 3.9)
    p[:, 1] += 1.05 * front * (.9 * chest + .75 * under - .8 * lip - .45 * bell(x, 0., 1.26) * bell(z, 183., 10.))
    p[:, 0] += 1.05 * np.sign(x) * trunk * (1.3 * bell(a, 19., 7.) * bell(z, 174., 10.) * ramp(1., 10., y)
                                             + .72 * bell(z, 135., 6.) * bell(a, 18., 7.))
    core = bell(a, 4.8, 3.8) * bell(z, 157., 11.8)
    p[:, 1] += 1.05 * front * (.54 * core - .25 * bell(x, 0., 1.16) * bell(z, 157., 12.6)
                                + .32 * bell(a, 13., 3.) * bell(z, 148., 7.))
    for level in (149., 155., 161.):
        p[:, 1] -= 1.05 * front * .21 * bell(z, level + .049 * a, 1.11) * bell(a, 5., 5.8)
    p[:, 1] -= 1.05 * back * (.47 * bell(a, 5., 3.45) * bell(z, 151., 15.) + .54 * bell(z, 181. + .4 * a, 7.) * bell(a, 10., 6.))
    collar = ramp(186., 198., z) * ramp(211., 203., z) * ramp(24., 15., a)
    roll = bell(a, 16., 8.1) * bell(z, 198., 6.3)
    p[:, 1] += front * (1.1 * roll - .22 * bell(a, 2., 1.) * bell(z, 196., 3.))
    p[:, 2] += .8 * bell(a, 12., 7.) * bell(z, 201., 5.6) * bell(y, 4., 7.) - .98 * bell(a, 24., 6.8) * bell(z, 204., 5.7)
    for side, (hip, knee, _) in LEG.items():
        # The inside head of the quadriceps extends farther down toward the patella.
        direction = norm(s.to[knee] - s.to[hip])
        delta = p - s.to[hip]
        dist = delta @ direction
        radial = delta - np.outer(dist, direction)
        r, u = radial[:, 0] * side, radial[:, 1]
        mid = 1.05 * ramp(.5, 9., dist) * ramp(58., 41., dist) * ramp(-.2, 9., x * side)
        p[:, 0] += side * mid * (1.39 * bell(dist, 24., 18.5) * ramp(1., 8., r)
                                 - .58 * bell(dist, 32., 17.) * ramp(-1., -8., r))
        p[:, 1] += mid * (.98 * bell(dist, 24., 21.) * ramp(1., 9., u) - .61 * bell(dist, 21., 20.) * ramp(-2., -11., u))
        hood = .72 * bell(r, -3.9, 3.8) * bell(dist, 45.5, 5.) - .38 * bell(r, -1., 4.) * bell(dist, 51., 1.6)
        p[:, 1] += 1.05 * ramp(2., 9., u) * ramp(0., 6., x * side) * (hood + .46 * bell(dist, 55., 3.1) * bell(r, .2, 4.6))
        r, u, down = ((p - s.to[knee]) * (side, 1., -1.)).T
        calf = 1.05 * ramp(-2., 7., x * side) * ramp(2., 9., down) * ramp(52., 38., down)
        p[:, 0] += side * calf * (.78 * bell(down, 19., 11.) * ramp(.7, 6., r) - .37 * bell(down, 14., 8.8) * ramp(-1., -5., r))
        p[:, 1] -= calf * .49 * bell(down, 16., 13.) * ramp(1., -6., u)

        # Biceps, triceps and the plane that flattens out near the crook.
        along, forward, outside, u, r = arm_axes(p, s, side)
        belly = ramp(.44, .92, arm) * ramp(15., 29., side * x) * bell(along, 21., 10.3) * .86
        p += np.outer(belly * (1.08 * ramp(1., 7., u) - .5 * ramp(-.7, -6., u)), forward)
        p += np.outer(belly * .5 * ramp(.4, 7., r), outside)
    p = soften(p, t, .60 * collar + .08 * roll, 7)
    return soften(p, t, .71 * bell(a, 20., 8.) * bell(z, 198., 7.8), 6)


def arm_axes(p, s, side):
    upper, fore, _ = ARM[side]
    d = p - s.to[upper]
    axis = norm(s.to[fore] - s.to[upper])
    front = norm(np.cross(np.cross(axis, [0, 1, 0]), axis))
    outside = norm(np.cross(axis, front)) * side
    return d @ axis, front, outside, d @ front, d @ outside


def ribcage(p, t, w):
    """Raise the armpit and blend the edge of the chest into the ribs."""
    x, y, z = p.T.copy()
    a = abs(x)
    arm = arm_share(w)
    crease = bell(a, 25., 7.3) * bell(y, 2.3, 10.6) * bell(z, 163.8, 14.9)
    p[:, 2] += 10.4 * crease * ramp(130., 148., z)
    p[:, 0] += crease * np.sign(x) * ramp(.12, .83, arm)
    front = ramp(1., 12., y) * (1. - ramp(.15, .83, arm))
    back = ramp(1., -9., y) * (1. - ramp(.11, .76, arm))
    center = bell(x, 0., 2.3) * bell(z, 182., 8.7)
    upper = bell(a, 11., 8.) * bell(z, 185.4, 6.5)
    side = bell(a, 13., 4.5) * bell(z, 180., 5.7)
    corner = bell(a, 17., 6.) * bell(z, 174., 5.)
    lower = bell(a, 11., 8.) * bell(z, 179.7, 2.97)
    p[:, 1] += front * (.78 * center + .64 * upper + .47 * side + .4 * corner - .76 * lower)
    cap = bell(a, 21., 6.3) * bell(z, 201., 6.5)
    p[:, 2] -= .63 * cap + .85 * bell(a, 11., 8.) * bell(y, 3., 7.) * bell(z, 204., 4.5)
    p[:, 0] += np.sign(x) * .82 * bell(a, 19., 5.9) * bell(z, 144., 11.3) * (1. - ramp(.1, .53, arm))

    # Let the obliques and the small steps in the abdominal wall meet above the navel.
    top = 167.8 - 4.9 * bell(a, 11., 5.9)
    p[:, 1] += .36 * front * (bell(z, top + 2.6, 3.1) * bell(a, 10., 7.7) - bell(z, top, .92) * bell(a, 10., 7.))
    p[:, 1] -= front * .3 * bell(a, 0., 1.3) * bell(z, 162., 9.)
    margin = 175.1 + .014 * (a - 9.) ** 2
    shade = front * (.25 * bell(z, margin, 1.94) * bell(a, 10., 9.6) + .22 * bell(a, 0., 1.37) * bell(z, 183., 11.)
                     + .095 * bell(z, top, 1.8) * bell(a, 10., 9.) + .08 * bell(a, 0., 1.07) * bell(z, 158., 12.2))
    for level in (149.6, 155.8, 162.):
        at = level + .01 * y + .49 * bell(a, 5., 2.6) + .035 * x
        p[:, 1] += front * bell(a, 4.5, 4.15) * (.57 * bell(z, at + 2.4, 2.05) - .35 * bell(z, at, 1.22))
        line = level + .54 * bell(a, 5., 2.6) + .033 * x
        shade += .115 * front * bell(z, line, 1.31) * bell(a, 4.2, 4.5)
    p[:, 1] += front * bell(a, 11.6 + .085 * (z - 146.), 3.2) * bell(z, 149., 10.) * .38
    p = soften(p, t, .52 * front * bell(z, 183., 10.) * ramp(18., 11., a), 3)
    shade += .145 * front * bell(a, 9. + .09 * (z - 146.), 1.63) * bell(z, 154., 12.)
    shade += .115 * front * bell(z, 194. + 1.35 * np.sin(.17 * (a - 3.)), 1.38) * bell(a, 10., 7.8)
    shade += .13 * back * bell(x, 0., 2.1) * bell(z, 177., 24.)
    shade += .082 * back * bell(a, 11., 6.2) * bell(z, 177. + .65 * (a - 8.), 2.44)
    shade += .104 * front * bell(a, 14., 2.69) * bell(z, 149.5 - 1.4 * (a - 11.8), 3.2)
    light = .08 * front * bell(a, 11., 9.8) * bell(z, 184., 7.)
    return p, 1. + 1.21 * (light - shade)


def contours(p, w):
    x, y, z = p.T
    a = abs(x)
    trunk = 1. - ramp(.1, .75, arm_share(w, upper=True))
    front, back = ramp(2., 10., y) * trunk, ramp(1., -9., y) * trunk
    pit = bell(a, 18., 4.5) * bell(z, 171., 12.7) * bell(y, 1.5, 7.)
    border = bell(a, 11., 8.) * bell(z, 174.2 + .15 * np.maximum(a - 9., 0.), 1.97)
    mid = bell(a, 0., 1.47) * bell(z, 182., 11.)
    navel = bell(a, 0., 1.08) * bell(z, 142.3, 1.37)
    crease = sum(bell(z, level + .044 * a, 1.14) * bell(a, 5., 4.1) for level in (149., 155., 161.))
    shade = front * (.125 * border + .065 * mid + .218 * navel + .044 * crease + .063 * bell(a, 11., 3.) * bell(z, 153., 12.))
    shade += .12 * pit + .09 * back * bell(x, 0., 1.89) * bell(z, 163., 25.)
    lit = .044 * front * bell(a, 10., 7.4) * bell(z, 182., 4.7) + .038 * front * bell(a, 5., 4.6) * bell(z, 157., 12.)
    return 1. + lit - shade


def breadth(s, p, w):
    """Span from the pecs through the deltoids and down the arms."""
    x, y, z = p.T.copy()
    a = abs(x)
    arm = arm_share(w)
    trunk = 1. - ramp(.05, .72, arm)
    front = trunk * ramp(1., 11., y)
    back = trunk * ramp(1., -10., y)
    pec = ramp(-1., 8., y) * trunk * bell(z, 175., 11.) * (.43 + .57 * bell(a, 10., 12.)) * ramp(24., 18., a)
    p[:, 2] -= 4.3 * pec
    ribs = bell(a, 18., 6.7) * bell(z, 164., 10.) * trunk
    p[:, 0] += np.sign(x) * 1.16 * (1.34 * ribs + .79 * bell(a, 18., 6.) * bell(z, 130., 13.) * trunk
                                    + 1.05 * bell(z, 181., 13.) * bell(a, 20., 4.6) * front)
    p[:, 1] += 1.16 * (.89 * front * bell(z, 182., 9.) * bell(a, 13., 6.9) - .81 * back * bell(z, 173., 17.) * bell(a, 9., 7.))
    p[:, 1] += front * (.42 * bell(z, 161., 9.) * bell(a, 4., 4.) + .35 * bell(z, 156., 9.) * bell(a, 13., 3.5))
    shade = front * (.12 * bell(z, 175.1 + .014 * (a - 9.) ** 2, 1.6) * bell(a, 10., 9.4)
                     + .082 * bell(a, 0., 1.96) * bell(z, 184., 8.)
                     + .12 * bell(a, 8. + .086 * (z - 146.), 1.5) * bell(z, 153., 11.5))
    shade += .11 * back * bell(a, 10., 8.5) * bell(z, 164. + .62 * a, 2.85)
    for level in (149.6, 155.8, 162.):
        shade += .055 * front * bell(z, level + .49 * bell(a, 5., 2.6) + .035 * x, 1.24) * bell(a, 4.5, 4.1)
    for side in ARM:
        along, forward, outside, u, r = arm_axes(p, s, side)
        use = ramp(.49, .88, arm) * ramp(16., 29., side * x)
        down = bell(along, 21., 11.) * ramp(37., 29., along)
        top = bell(along, 7., 7.1)
        biceps = down * (1.19 * ramp(1., 7., u) - .87 * ramp(-.7, -6., u))
        cap = top * (.52 * ramp(1., 6., u) - .41 * ramp(-1., -6., u))
        outer = (1.24 * down + 1.17 * top) * ramp(.4, 7., r) - .46 * down * ramp(.1, -6., r)
        p += np.outer(use * 1.15 * (biceps + cap), forward)
        p += np.outer(use * 1.15 * outer, outside)
        shade += .109 * use * bell(along, 15.5 - .46 * r, 2.7) * ramp(-2., 6., u)
    return 1. - 1.25 * shade


def folds(p, t, w):
    """Blend over the folds, along the surface on either side of the armpit."""
    x, y, z = p.T.copy()
    a = abs(x)
    socket = bell(a, 25., 8.5) * bell(z, 169., 12.7) * bell(y, 1., 11.)
    below = bell(z, 164., 12.7) * bell(a, 23., 6.5) * bell(y, 0., 10.2)
    p[:, 0] += 2. * np.sign(x) * below * (2. * arm_share(w, upper=True) - 1.)
    p = soften(p, t, socket * .87, 38)
    relax(p, t, w, socket, 35)

    x, y, z = p.T.copy()
    a = abs(x)
    rear = bell(a, 42., 6.) * bell(z, 143., 8.) * bell(y, 1., 6.)
    pelvis = bell(z, 115., 8.) * bell(a, 12., 12.) * ramp(1., -12., y)
    p = soften(p, t, .94 * .79 * rear, 5)
    relax(p, t, w, pelvis, 21)
    x, y, z = p.T
    front = bell(abs(x), 24., 4.3) * bell(y, 7.4, 5.6) * bell(z, 173., 6.3)
    p = soften(p, t, .9 * .74 * front, 16)
    relax(p, t, w, front, 14)
    return p


def back_and_sides(p, t, w):
    """Carry the slope of the shoulder blades down to the waist."""
    x, y, z = p.T.copy()
    a = abs(x)
    arm = arm_share(w)
    front = ramp(4., 14., y) * (1. - ramp(.04, .75, arm))
    back = ramp(1., -8., y) * (1. - ramp(.05, .66, arm))
    chest = bell(a, 10., 10.5) * bell(z, 175.5, 7.8)
    p[:, 1] += front * (-1.62 * chest + .47 * bell(a, 10., 9.3) * bell(z, 166.1, 3.6)
                        - .48 * bell(a, 0., 1.98) * bell(z, 181., 8.4))
    side = 1.21 * bell(a, 20., 5.5) * bell(z, 172., 11.3) + .6 * bell(a, 20., 5.) * bell(z, 156., 7.6)
    p[:, 0] += np.sign(x) * (1. - ramp(.13, .68, arm)) * side
    lat = bell(a, 19., 5.4) * bell(z, 164., 9.7) * bell(y, -6.5, 7.6)
    p[:, 1] -= .56 * lat + .64 * back * bell(a, 13., 5.8) * bell(z, 174., 10.4)
    p[:, 0] += np.sign(x) * lat * .34
    nape = bell(a, 14., 9.) * bell(y, 1., 11.) * bell(z, 201., 6.1)
    p[:, 2] += nape * 1.2 - .55 * bell(a, 25., 6.) * bell(z, 202., 5.9)
    collar = bell(z, 196., 6.) * ramp(26., 15., a) * ramp(4., 13., y)
    p = soften(p, t, .47 * collar + .37 * front * bell(z, 176., 7.5) + .18 * nape, 4)
    fold = bell(a, 22., 5.8) * bell(z, 163., 9.3) * bell(y, -2.9, 7.8)
    p = soften(p, t, .52 * lat + .34 * fold, 9)
    relax(p, t, w, fold, 20)
    low = bell(z, 171.9 + .036 * (a - 10.) ** 2, 1.65) * bell(a, 11., 9.)
    shade = front * (.105 * low + .094 * bell(a, 0., 1.78) * bell(z, 180., 12.)
                     + .09 * bell(a, 17.6, 2.7) * bell(z, 174., 8.))
    shade += back * (.086 * bell(a, 0., 1.94) * bell(z, 170., 21.)
                     + .143 * bell(z, 160. + .88 * a, 2.8) * bell(a, 11., 7.6)
                     + .071 * bell(a, 5.3, 1.9) * bell(z, 145., 12.2))
    light = back * (.103 * bell(z, 177. + .29 * a, 6.5) * bell(a, 10., 6.) + .07 * bell(a, 3.5, 1.7) * bell(z, 157., 18.))
    light += front * (.085 * bell(a, 11., 7.) * bell(z, 177.5, 3.3) + .051 * bell(z, 196. - .012 * (a - 13.) ** 2, 2.17))
    x, y, z = p.T
    pivot = bell(abs(x), 23., 6.) * bell(z, 168., 10.) * bell(y, -3., 8.)
    relax(p, t, w, pivot, 10)
    p = soften(p, t, pivot * .65, 3)
    return even(p, t), 1. + light - shade


def bind(s, p, t, w):
    """Share the shoulder arc with the clavicle and the chest, then bend the legs."""
    x, y, z = p.T
    a = abs(x)
    for side, (upper, fore, _) in ARM.items():
        bicep = BICEP[side]
        collar = 'Clavicle' + ('R' if side < 0 else 'L')
        axis = s.to[fore] - s.to[upper]
        along = (p - s.to[upper]) @ norm(axis)
        across = x * side
        total = w[upper] + w[bicep] + w['Chest'] + w[collar]
        anchor = across - .2 * (z - 180.) + ramp(-11., 14., y)
        arm = ramp(1., 47., anchor)
        arm += ramp(185., 160., z) * (ramp(1., 47., (across - 23.) * 1.48 + 24.5) - arm)
        pit = bell(a, 25., 6.) * bell(z, 168., 10.) * bell(y, 1., 12.)
        arm += .12 * pit * (ramp(27., 33., across) - arm)
        arm *= total
        safe = ramp(.1, 12., across) * ramp(144., 164., z) * ramp(207., 199., z)
        twist = ramp(.28, 1., along / np.linalg.norm(axis))
        lift = .36 * ramp(159., 190., z) * ramp(5., 19., across)
        hold = .36 * .74 * ramp(22., -2., along)
        w[collar] += safe * ((total - arm) * lift + arm * hold - w[collar])
        w['Chest'] += safe * ((total - arm) * (1. - lift) - w['Chest'])
        w[upper] += safe * (arm * (1. - hold) * (1. - twist) - w[upper])
        w[bicep] += safe * (arm * (1. - hold) * twist - w[bicep])
    relax(p, t, w, bell(a, 24., 11.) * bell(z, 172., 21.) * bell(y, 1., 16.), 31)

    # The inside of a stride shares most of its motion between the two hips.
    total = w['RearThigh'] + w['LeadThigh'] + w['Pelvis']
    hips = ramp(74., 96., z) * ramp(150., 128., z)
    legs = total * ramp(148., 82., z)
    for side, (thigh, _, _) in LEG.items():
        w[thigh] += hips * (legs * ramp(-18., 18., side * x) - w[thigh])
    w['Pelvis'] = np.maximum(0., total - w['LeadThigh'] - w['RearThigh'])
    for side, (thigh, shin, foot) in LEG.items():
        axis = norm(s.to[foot] - s.to[thigh])
        direction = -norm(np.cross(axis, [1., 0., 0.]))
        d = p - s.to[shin]
        dist = d @ axis
        # The back of a bent knee needs a wider transition than the kneecap.
        width = 18. + 8. * ramp(4., -4., d @ direction)
        both = w[thigh] + w[shin]
        amount = ramp(45., 33., abs(dist)) * ramp(-3., 5., x * side)
        w[shin] += amount * (both * ramp(-width, width, dist) - w[shin])
        w[thigh] = both - w[shin]


def panels(p, t, w):
    """Round the deltoid. Place the lower pec border and the iliac crest."""
    x, y, z = p.T.copy()
    a = abs(x)
    trunk = (1. - ramp(.085, .65, arm_share(w))) * ramp(32., 20., a)
    front = ramp(3., 12., y) * trunk
    back = ramp(-2., -8., y) * trunk
    blade = bell(z, 173., 18.) * bell(a, 12., 7.4) * ramp(-4., -10., y)
    collar = bell(z, 197., 6.8) * bell(a, 13., 9.)
    pit = bell(z, 171., 10.) * bell(a, 22., 6.) * bell(y, -7.2, 5.2)
    smooth = soften(p.copy(), t, np.clip(.83 * blade + .68 * collar + .71 * pit, 0., .9), 5)
    p += 1.04 * (smooth - p)
    cap = bell(z, 191.2, 9.9) * bell(a, 27., 6.3) * bell(y, 2.4, 13.)
    p[:, 0] += 1.04 * 1.68 * cap * np.sign(x)
    p[:, 2] += 1.04 * (.96 * cap - .36 * collar)
    p[:, 1] += 1.04 * .96 * bell(y, 13., 4.5) * bell(a, 25., 6.) * bell(z, 189., 8.9)
    arch = 170.2 + 2.74 * bell(x, 0., 4.8) + .03 * (a - 11.6) ** 2
    fan = bell(a, 11., 9.7)
    groove = bell(z, arch, 1.65) * fan
    fold = bell(z, arch + 2.94, 3.85) * fan
    p[:, 1] += .85 * front * (.73 * fold - .6 * groove + .52 * bell(a, 16., 5.) * bell(z, 180., 8.)
                              + .54 * bell(a, 1., 2.6) * bell(z, 181., 9.6))
    p[:, 2] -= .85 * 1.65 * bell(z, 176., 9.) * front * fan
    flank = bell(a, 19., 6.5) * bell(z, 160., 7.5)
    crest = bell(a, 18., 6.) * bell(z, 137., 7.)
    p[:, 0] += np.sign(x) * 1.32 * trunk * (.9 * flank + .92 * crest + .47 * bell(a, 18., 4.) * bell(z, 171., 8.))
    p[:, 1] -= 1.32 * .64 * back * bell(z, 177., 13.) * bell(a, 10., 7.)

    # The rectus abdominis has broad planes separated by shallow grooves.
    fold = sum(bell(z, h + .38 * bell(a, 4., 4.6) + .027 * x, 1.35) * bell(a, 5., 4.8) for h in (148., 156., 163.7))
    ribs = sum(bell(z, h + .42 * bell(a, 4., 4.8) + .027 * x, 2.9) * bell(a, 5., 4.5) for h in (151.8, 159.8, 167.))
    slope = bell(a, 10.8 + .124 * (z - 156.), 2.7) * bell(z, 156., 10.)
    mid = bell(a, 0., 1.3) * bell(z, 156.8, 13.7)
    oblique = bell(a, 14.8 - .185 * (158. - z), 3.98) * bell(z, 152., 11.)
    p[:, 1] += 1.35 * front * (.52 * ribs - .27 * fold - .26 * slope + .64 * oblique - .28 * mid)
    p[:, 0] += 1.35 * front * bell(z, 155., 12.) * bell(a, 8., 6.) * np.sign(x) * .46
    navel = bell(x, 0., .925) * bell(z, 142.3 + .09 * x, .73)
    shadow = front * (.129 * groove + .053 * bell(z, 172.5, 1.83) * fan + .064 * mid + .074 * slope
                      + .087 * fold + .101 * bell(a, 15., 3.) * bell(z, 158., 9.) + .223 * navel)
    light = front * (.102 * ribs + .06 * oblique + .045 * bell(z, arch + 5., 3.6) * fan)
    light += .042 * cap + .067 * back * bell(a, 7., 9.3) * bell(z, 178., 6.)
    return even(p, t, 5), 1. + 1.18 * (light - shadow)


def fair(p, t, amount, radius):
    """Project toward a local tangent plane, ignoring the far side of a fold."""
    ids = np.flatnonzero(amount > 1.e-3)
    if not len(ids):
        return p
    tree = KDTree(len(p))
    for i, point in enumerate(p):
        tree.insert(point, i)
    tree.balance()
    n = road.normals(p, t)
    a, b, c = p[t.T]
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    share = np.bincount(t.ravel(), area.repeat(3), minlength=len(p))
    edges = [(i, j) for i in ids for _, j, _ in tree.find_range(p[i], 2.4 * radius)]
    i, j = np.asarray(edges, dtype=np.int32).T
    delta = p[j] - p[i]
    near = np.exp(-np.sum(delta ** 2, axis=1) / radius ** 2)
    weight = share[j] * near * np.clip((n[i] * n[j]).sum(1) * 1.2, 0., 1.)
    total = np.maximum(1.e-6, np.bincount(i, weight, minlength=len(p)))

    def mean(data):
        sums = [np.bincount(i, values * weight, minlength=len(p)) for values in data.T]
        return np.stack(sums, 1)[ids] / total[ids, None]

    normal = road.unit(mean(n[j]))
    gap = np.sum(normal * mean(delta), axis=1)
    p[ids] += normal * (gap * amount[ids])[:, None]
    return p


def blades(p, t):
    """Keep the scapulae broad and the sternum almost flat."""
    x, y, z = p.T.copy()
    a = abs(x)
    back = bell(z, 162.2, 8.3) * bell(a, 8., 6.5) * ramp(-6., -10., y)
    pit = bell(z, 172.8, 7.) * bell(a, 22., 4.7) * ramp(-2., -8., y)
    front = ramp(8., 16., y) * ramp(24., 17., a)
    neck = bell(z, 196., 5.) * bell(a, 13.6, 6.1)
    fair(p, t, np.clip(.96 * back + .66 * pit + .32 * neck, 0., .98), 2.9)
    fair(p, t, np.clip(.84 * back + .53 * pit + .34 * neck, 0., .88), 2.1)
    center = bell(a, 0., 3.4) * bell(z, 176., 9.8)
    arc = 170.8 + 3.18 * bell(a, 0., 4.3) + .028 * (a - 11.5) ** 2
    inner = bell(a, 11.6, 7.8) * bell(z, arc + 1.3, 3.8)
    p[:, 1] += .71 * front * (.67 * center - .55 * inner + .63 * bell(z, arc - 2.4, 3.3) * bell(a, 11., 10.))
    p[:, 2] += .71 * front * (1.42 * bell(z, 173., 8.) * bell(a, 0., 4.6) - .95 * inner)
    flank = bell(a, 10.5, 3.3) * bell(z, 155., 11.6)
    p[:, 1] += 1.45 * front * (.61 * flank + .32 * bell(a, 11., 6.) * bell(z, 145., 7.))
    p[:, 0] += 1.27 * np.sign(x) * ramp(25., 19., a) * bell(a, 16., 5.3) * bell(z, 138., 9.) * .57
    p[:, 2] -= .96 * bell(a, 18., 9.) * bell(z, 198., 7.) * .23
    top = bell(a, 34.1, 5.1) * bell(z, 174., 14.)
    p[:, 0] += np.sign(x) * 1.32 * .78 * top
    p[:, 1] += 1.32 * .82 * top * np.tanh((y - 3.) / 6.)
    shadow = .053 * front * bell(z, arc - .67, 1.83) * bell(a, 12., 10.)
    lit = front * (.18 * inner + .127 * center + .085 * flank + .05 * bell(a, 11., 7.) * bell(z, 179., 7.))
    return even(p, t, 3), 1. + lit - shadow


def chest(p, t, dye):
    """Round off the sternum, sleeve edge and clavicles under painted light."""
    x, y, z = p.T.copy()
    a = abs(x)
    front = ramp(5., 13., y) * ramp(24., 17., a)
    lip = bell(a, 8.5, 7.6) * bell(z, 174.4, 4.85)
    center = bell(x, 0., 2.65) * bell(z, 179., 9.8)
    base = bell(a, 8., 10.) * bell(z, 169.15, 2.8)
    p[:, 1] += front * (1.34 * center + .57 * base - 1.06 * lip - .5 * bell(a, 8., 8.) * bell(z, 182., 7.))
    p[:, 2] += front * (.49 * bell(z, 172.7, 6.) * bell(a, 10., 9.5) - .75 * bell(z, 173., 4.) * bell(a, 1., 3.))
    p[:, 1] += front * (.48 * bell(a, 16., 4.5) * bell(z, 175., 7.) + .5 * bell(a, 13., 4.9) * bell(z, 166., 5.))
    fair(p, t, .85 * bell(a, 12., 12.) * bell(z, 176., 8.) * front, 2.15)
    shell = bell(a, 34., 5.5) * bell(z, 174., 11.)
    shoulder = bell(a, 26., 6.) * bell(z, 186., 6.) * ramp(6., 14., y)
    p[:, 0] += np.sign(x) * (.85 * shell - .78 * bell(a, 27., 3.) * bell(z, 173., 9.) * bell(y, 6., 8.))
    p[:, 1] += .56 * shell * np.tanh((y - 5.) / 6.) + .52 * shoulder
    p[:, 2] -= .83 * bell(z, 201.2, 5.) * bell(a, 13., 6.2) * bell(y, 3., 9.)
    fair(p, t, .75 * bell(z, 198.2, 5.8) * bell(a, 14., 7.), 2.68)
    band = front * ramp(159., 171., z) * ramp(197., 190., z)
    fade = band * (.45 + .24 * bell(a, 9., 7.) * bell(z, 173.3, 5.4))
    dye += fade[:, None] * (np.array([.615, .239, .105]) - dye)
    arc = 170.3 + 1.8 * bell(x, 0., 5.) + .024 * (a - 12.) ** 2
    light = front * (-.064 * bell(z, arc, 1.8) * bell(a, 11., 9.) + .041 * bell(z, 180., 6.3) * bell(a, 12., 8.))
    light += front * (.033 * bell(a, 2.1, 2.) * bell(z, 160., 6.3) - .075 * bell(a, 5., 4.5) * bell(z, 148. + .045 * x, 1.6))
    dye *= 1. + light[:, None]
    return even(p, t, 5)


def ribs(p, faces, weights, dye):
    """Raise the underarm fold and turn the chest into the front and back of the shoulder."""
    arm = ramp(.18, .88, arm_share(weights, upper=True))
    # Work up in small steps so the floor of the armpit rises without folding over itself.
    for _ in range(5):
        x, y, z = p.T
        pit = bell(abs(x), 26.7 - .24 * (z - 173.), 6.65) * bell(z, 173., 10.) * bell(y, 2. + .11 * x, 9.8)
        p[:, 2] += .945 * pit
        p[:, 0] += .03 * np.sign(x) * pit * (arm - .5)

    x, y, z = p.T.copy()
    a, side = abs(x), np.sign(x)
    cap = bell(a, 28., 10.) * bell(z, 191., 8.)
    p[:, 2] -= 1.232 * bell(a, 23., 8.1) * bell(z, 199.3, 6.1) * ramp(205., 202., z) + .80 * cap
    p[:, 0] -= side * (.377 * bell(a, 34., 3.8) * bell(z, 192., 8.5) + .319 * bell(a, 21.9, 6.8) * bell(z, 174., 9.2))
    fair(p, faces, .36 * cap * ramp(181., 189., z), 2.4)

    x, y, z = p.T.copy()
    a = abs(x)
    front = ramp(4., 13., y) * ramp(25., 18., a)
    rear = ramp(-4., -11., y) * ramp(28., 21., a)
    edge = 171.5 + 1.9 * bell(a, 0., 4.8) + .024 * (a - 11.8) ** 2 - .052 * x
    outer = bell(a, 13.1, 6.8)
    pad = bell(z, edge + 4., 5.8) * outer
    border = bell(z, edge, 1.8) * bell(a, 10.3, 9.3)
    sternum = bell(a, 0., 1.82) * bell(z, 182., 8.1)
    collar = bell(z, 191.5 + .21 * a, 1.9) * bell(a, 9., 8.2)
    p[:, 1] += .77 * front * (.91 * pad - .58 * border - .40 * sternum + .44 * collar)
    p[:, 2] += .77 * front * (.7 * bell(z, 171.8, 6.1) * outer - .65 * bell(z, 178., 10.3) * bell(a, 5.7, 4.4))
    flank = bell(a, 13.8, 5.3) * bell(z, 153., 13.)
    p[:, 0] += .68 * side * (.64 * flank + .70 * bell(a, 20., 4.9) * bell(z, 160., 8.))
    p[:, 1] += .68 * front * (.77 * flank + .49 * bell(a, 6.5, 7.) * bell(z, 137., 9.))
    blade = bell(a, 13.8, 5.7) * bell(z, 181.2, 10.)
    groove = bell(a, 0., 3.2) * bell(z, 168., 18.)
    p[:, 1] -= rear * (.65 * blade - .5 * groove)

    oblique = 148. + .31 * a + .04 * x
    light = front * (.047 * pad - .137 * border - .074 * sternum + .052 * collar
                     - .078 * bell(z, 166. - .16 * x, 1.7) * bell(a, 7., 6.) + .045 * bell(a, 12., 6.7) * bell(z, 146., 7.)
                     - .112 * bell(a, 9.8, 1.8) * bell(z, 153., 12.) - .047 * bell(z, oblique, 2.) * bell(a, 15., 3.8))
    light += rear * (.065 * blade - .10 * groove)
    light -= .0394 * bell(a, 26., 7.) * bell(z, 176.5, 6.8) * bell(y, 5., 10.)
    dye *= 1. + light[:, None]
    dye += .12 * (front * bell(a, 9., 11.) * bell(z, 181., 7.5))[:, None] * (np.array([.59, .209, .097]) - dye)
    return even(p, faces, 2)


def girdle(s, p, faces, w):
    """Let the collar support the shoulder cap. Below it the arm turns independently of the ribs."""
    x, y, z = p.T
    for side, (upper, fore, _) in ARM.items():
        biceps = BICEP[side]
        collar = 'ClavicleR' if side < 0 else 'ClavicleL'
        axis = s.to[fore] - s.to[upper]
        along = (p - s.to[upper]) @ axis / (axis @ axis)
        radius = np.linalg.norm(p - s.to[upper] - along[:, None] * axis, axis=1)
        across = side * x
        share = .6 * ramp(.5, 11., across) * ramp(144., 160., z) * ramp(207., 196., z)
        seam = across - 25.3 + .32 * (z - 178.) * ramp(198., 165., z) + .15 * (y - 4.)
        total = w[upper] + w[biceps] + w['Chest'] + w[collar] + w['Spine']
        arm = ramp(-34.32, 34.32, seam)
        arm += .07 * ramp(195., 165., z) * ramp(13., 25., across) * (arm - ramp(15., 7., radius))
        arm = np.clip(arm, 0., 1.)
        roll = ramp(.605, 1., along)
        rise = .02 * ramp(4., 21., across) * ramp(151., 181., z)
        cap = .75 * ramp(30., 1., along * np.linalg.norm(axis))
        w[upper] += share * (total * arm * (1. - cap) * (1. - roll) - w[upper])
        w[biceps] += share * (total * arm * (1. - cap) * roll - w[biceps])
        w[collar] += share * (total * ((1. - arm) * rise + arm * cap) - w[collar])
        w['Chest'] += share * (total * (1. - arm) * (1. - rise) - w['Chest'])
        w['Spine'] *= 1. - share
    relax(p, faces, w, bell(abs(x), 25., 10.) * bell(z, 171., 19.) * bell(y, 2., 18.), 33)


def collarbones(p, faces, dye):
    """Follow the slope from the neck to the outside of each deltoid in the open pose."""
    x, y, z = p.T.copy()
    a, side = abs(x), np.sign(x)
    outer = ramp(190., 201., z)
    tilt = ramp(9., -9., x)
    p[:, 2] -= (.42 + tilt * 1.64) * bell(a, 21.15, 6.3) * outer
    p[:, 2] += .74 * (.87 + .28 * tilt) * bell(a, 11.8, 5.2) * bell(z, 202., 5.7) * ramp(208., 205., z)
    p[:, 2] -= .68 * bell(a, 26., 8.3) * outer
    base = ramp(193., 202., z) * ramp(211., 206., z)
    p[:, 0] += side * (.94 * bell(a, 7.5, 3.4) * base + .30 * bell(a, 9., 6.) * bell(z, 197., 5.))
    p[:, 1] += .46 * np.tanh((y - 4.) / 5.) * bell(a, 3., 7.) * base
    fair(p, faces, .85 * bell(a, 20., 10.8) * bell(z, 201.5, 4.5), 3.4)

    x, y, z = p.T.copy()
    a = abs(x)
    p[:, 0] += side * (.80 * bell(a, 34., 6.1) * bell(z, 188.8, 9.9) - .53 * bell(a, 38., 3.1) * bell(z, 176., 6.6))
    p[:, 1] += .576 * bell(a, 30., 6.) * bell(z, 186., 7.9) * np.tanh((y - 2. - .15 * x) / 5.)
    crease = bell(a, 21. + .34 * (z - 178.), 2.5) * bell(z, 181., 9.)
    cap = bell(a, 31.5, 5.4) * bell(z, 186., 7.6)
    front = ramp(3., 12., y) * ramp(24., 18., a)
    arm = ramp(2., 10., y - .13 * x) * ramp(8., 18., a)
    p[:, 1] -= .639 * arm * crease
    band = bell(z, 191.1 + .235 * a, 1.82) * bell(a, 8.9, 9.)
    notch = bell(a, 0., 2.4) * bell(z, 192., 3.8)
    sternum = bell(a, 0., 1.55) * bell(z, 181., 9.)
    shelf = bell(z, 171.5 + .025 * (a - 10.2) ** 2 - .043 * x, 1.62) * bell(a, 9., 8.2)
    rim = bell(z, 176.5 + .029 * (a - 12.) ** 2 - .032 * x, 4.5) * bell(a, 11.8, 8.1)
    p[:, 1] += .68 * front * (.41 * band - .65 * notch - .45 * sternum - .46 * shelf + 1.1 * rim)
    p[:, 2] += .68 * front * (.84 * rim - .56 * bell(a, 6., 4.) * bell(z, 173., 8.))
    p[:, 0] += side * (.454 * bell(a, 18., 4.6) * bell(z, 153.5, 9.) + .351 * bell(a, 34.5, 4.9) * bell(z, 171.3, 6.))
    rib = bell(a, 10.8, 3.1) * bell(z, 161., 10.)
    midline = bell(a, 0., 1.24) * bell(z, 156., 9.)
    p[:, 1] += .63 * front * (.7 * bell(a, 6., 4.9) * bell(z, 151., 11.) - .57 * rib - .4 * midline)
    light = front * (.057 * band - .108 * notch - .09 * sternum - .08 * shelf + .06 * rim - .097 * rib - .065 * midline)
    light += arm * (.059 * cap - .097 * crease - .06 * bell(a, 30., 4.5) * bell(z, 177., 3.3))
    dye *= 1. + .8 * light[:, None]
    dye += (.13 * front * bell(z, 180., 19.))[:, None] * (np.array([.56, .20, .086]) - dye)
    dye -= (.72 * front * bell(z, 175., 22.))[:, None] * np.array([.022, .016, .006])
    return even(p, faces, 3)


def proportions(s, p, faces, w, dye):
    """Move the abdominal landmarks together, keeping the pelvis and rib cage tied to the rig."""
    x, y, z = p.T.copy()
    a, side = abs(x), np.sign(x)
    arms = arm_share(w)
    trunk = (1. - ramp(.18, .65, arms)) * ramp(35., 24., a)
    front = ramp(1., 10., y)
    rise = ramp(91., 136., z) * ramp(187., 138., z)
    p[:, 2] += 7.5 * (.68 + .32 * front) * trunk * rise
    flank = .146 * bell(z, 145., 22.) + .076 * bell(z, 162., 17.) + .020 * bell(z, 133., 13.)
    p[:, 0] += trunk * (.86 * side * bell(z, 128., 8.8) * ramp(13., 21., a) - .87 * x * flank)
    p[:, 1] -= .0348 * bell(z, 153., 19.) * (y - 2.) * trunk
    # Trochanter, outward bow of the quadriceps and its inner teardrop above the knee.
    p[:, 0] += side * (.664 * bell(z, 121., 9.) * bell(a, 18., 7.) - .864 * bell(z, 94., 17.) * ramp(16., 24., a)
                       - .36 * bell(a, 4.4, 3.2) * bell(z, 85., 9.))
    p[:, 1] += .456 * bell(a, 7.3, 4.3) * bell(z, 75., 6.) * ramp(2., 9., y)
    p[:, 1] += trunk * front * (.55 * bell(a, 10., 8.) * bell(z, 181., 8.) - .38 * bell(a, 6.6, 7.) * bell(z, 158., 8.)
                                + .51 * bell(a, 12.6, 5.4) * bell(z, 151., 9.))
    back = ramp(-1., -9., y) * trunk
    blade = bell(a, 14., 6.8) * bell(z, 183. - .39 * a, 8.3)
    furrow = bell(a, 5.8 + .25 * (z - 171.), 1.85) * bell(z, 180., 9.)
    p[:, 1] -= .73 * back * (1.38 * blade - .72 * furrow)
    light = back * (.065 * blade - .092 * furrow)
    light += front * trunk * (.032 * bell(a, 6., 4.) * bell(z, 160., 10.) - .052 * bell(z, 174., 1.8) * bell(a, 11., 8.))
    dye *= 1. + .73 * light[:, None]

    # The two arm sockets sit at different heights in the guard.
    for _ in range(3):
        x, y, z = p.T
        fold = bell(abs(x), 25.6 - .22 * (z - 176.), 6.2) * bell(z, 177., 10.8) * bell(y, 2. + .134 * x, 10.6)
        p[:, 2] += .76 * (.69 * bell(x, -25., 16.) + .36 * bell(x, 25., 16.)) * fold
    x = p[:, 0].copy()
    for side in ARM:
        along, forward, outward, depth, offset = arm_axes(p, s, side)
        zone = ramp(14., 31., x * side) * ramp(.13, .78, arms) * ramp(43., 36., along) * ramp(6., 21., along)
        belly = bell(along, 26.5, 10.8)
        lift = .94 * belly * (1.68 + .6 * ramp(3., -2., offset)) + .814 * bell(along, 33., 5.8)
        swell = .536 * belly + .459 * bell(along, 34., 7.)
        p += np.outer((1.24 if side > 0 else .89) * zone * np.tanh((offset - 1.9) / 3.5) * lift, outward)
        p += np.outer(zone * swell * np.tanh(depth / 4.), forward)
        light = .063 * bell(along, 24., 7.) * ramp(2., 8., depth) - .068 * bell(along, 35.3, 2.4) * ramp(.2, 5., depth)
        dye *= 1. + .73 * (zone * light)[:, None]
    x, y, z = p.T
    ribs = ramp(13., 22., abs(x)) * ramp(30., 23., abs(x)) * bell(z, 161., 21.) * ramp(15., 8., abs(y - 2.))
    return even(soften(p, faces, .61 * ribs, 11), faces, 3)


def upper_arms(s, p, faces, w):
    """Transfer the weight on the biceps away from the trunk as the arm lifts."""
    x, _, z = p.T
    for side, (upper, fore, _) in ARM.items():
        biceps = BICEP[side]
        collar = 'ClavicleR' if side < 0 else 'ClavicleL'
        along, _, _, depth, offset = arm_axes(p, s, side)
        across = x * side
        band = ramp(45., 35., along) * ramp(146., 160., z) * ramp(14., 30., across)
        bone = ramp(12., 34., along) * ramp(17., 8., np.hypot(depth, offset))
        arm = bone + (1. - bone) * .12 * ramp(24., 36., across) * ramp(195., 182., z)
        shoulder = bell(across, 31., 8.) * bell(z, 186., 13.) * ramp(20., 32., across)
        share = np.clip(band * (.88 * arm - .06 * shoulder), 0., 1.)
        take = share * (w[collar] + w['Chest'] + w['Spine'])
        total = w[upper] + w[biceps] + take
        roll = ramp(.37, .90, (along + .3 * offset) / np.linalg.norm(s.to[fore] - s.to[upper]))
        muscle = w[biceps] + take * roll
        w[biceps] = muscle + .45 * band * (total * roll - muscle)
        w[upper] = total - w[biceps]
        for key in (collar, 'Chest', 'Spine'):
            w[key] *= 1. - share
    relax(p, faces, w, bell(abs(x), 30., 12.) * bell(z, 175., 14.), 16)


def lower_leg(s, p):
    """Carry the quadriceps into a broad knee, then taper to the ankle."""
    x, y, z = p.T.copy()
    for side, chain in LEG.items():
        hip, knee, ankle = [s.to[bone] for bone in chain]
        thigh = ramp(hip[2], knee[2], z)
        shin = ramp(knee[2], ankle[2], z)
        axis = hip[:2] + np.outer(thigh, knee[:2] - hip[:2]) + np.outer(shin, ankle[:2] - knee[:2])
        lateral = (x - axis[:, 0]) * side
        front = np.tanh((y - axis[:, 1]) / 5.8)
        reach = ramp(0., 4., x * side) * ramp(123., 111., z) * ramp(2., 12., z)
        outer = ramp(1.2, 9.4, lateral)
        inner = ramp(-.8, -6.5, lateral)
        high = bell(z, 98., 15.7)
        joint = bell(z, 70.2, 9.3)
        calf = bell(z, 51., 8.2)
        heel = bell(z, 24., 13.3)
        swell = 1.32 * joint - .29 * calf + .72 * heel
        p[:, 0] += side * reach * ((outer - .77 * inner) * swell - high * (1.48 * outer - .19 * inner))
        p[:, 1] += reach * front * (.39 * joint - .31 * high + .13 * calf + .27 * heel)
        # Keep the medial head of the calf high and the ridge of the tibia visible below it.
        p[:, 0] -= side * reach * inner * (.53 * bell(z, 57., 8.1) + .35 * bell(z, 39., 12.))
        p[:, 1] += .33 * reach * bell(lateral, .7, 2.4) * bell(z, 42., 16.) * ramp(.4, .92, front)


def deltoids(s, p, weights):
    """Carry the fold at the armpit with the ribs when the elbow rises.

    The three columns model the arm, collar and upper-arm twist. Each
    row is a brush on the open figure, shared across the two shoulders.
    The blend conserves the existing local weights, including the neck.
    """
    lateral, y, z = p.T
    x = abs(lateral)
    pads = np.column_stack((
        np.ones_like(x), (x - 24.) * .075, (z - 177.) * .055, (y - 2.) * .066,
        bell(z, 168., 11.) * bell(y, 0., 12.) * bell(x, 24., 7.),
        bell(z, 179., 13.) * bell(y, -6., 11.) * bell(x, 25., 12.),
        bell(z, 193., 9.) * bell(x, 22., 11.),
        bell(z, 176., 13.) * bell(y, 15., 12.) * bell(x, 21., 12.),
        bell(x, 31., 8.) * bell(z, 172., 16.),
        bell(x, 16., 11.) * bell(z, 186., 13.),
        bell(y, 6., 16.) * bell(z, 168., 8.) * bell(x, 19., 9.),
        bell(x, 29., 9.) * bell(z, 189., 13.) * bell(y, -5., 9.),
        np.tanh((x - 24.) * .2) * np.tanh((z - 179.) * .08),
        np.tanh((y - 5.) * .11) * np.tanh((z - 178.) * .08),
    ))
    offset, lift, twist = (pads @ np.array([
        [ .246185, -.148465,  .347512],
        [ .284499,  .000603,  .402201],
        [ .089870,  .160006,  .075893],
        [ .005561, -.075750,  .066768],
        [-.157821,  .204346, -.224197],
        [-.062827,  .178007, -.325133],
        [-.248525, -.155245,  .018164],
        [-.117954, -.203206, -.337630],
        [-.116541,  .098372,  .338041],
        [-.052699, -.055282, -.183606],
        [ .097723,  .147616, -.058160],
        [ .137991, -.043436,  .014140],
        [-.232487,  .267589, -.053860],
        [-.144304,  .230597,  .164530],
    ])).T
    patch = ramp(3., 17., x) * ramp(45., 35., x) * ramp(149., 163., z) * ramp(204., 191., z)
    for side, (upper, _, _) in ARM.items():
        along = arm_axes(p, s, side)[0]
        blend = patch * (lateral * side > 0.)
        arm = ramp(-1., 1., (x - 25. + .16 * (z - 177.) + .025 * (y - 6.)) / 23. + offset)
        collar = ramp(-1., 1., -.53 + .27 * ramp(163., 190., z) + .21 * ramp(28., 3., along) + lift)
        roll = ramp(-1., 1., 2. * (along / 38.65 - .6) / .51 - 1. + twist)
        cap = (.05 + .48 * ramp(31., 0., along)) * collar
        shaft = arm * (1. - cap)
        bones = upper, BICEP[side], 'ClavicleR' if side < 0 else 'ClavicleL', 'Chest', 'Spine'
        shares = (shaft * (1. - roll), shaft * roll, (1. - arm) * collar + arm * cap,
                  (1. - arm) * (1. - collar), 0.)
        total = sum(weights[key] for key in bones)
        for bone, share in zip(bones, shares):
            weights[bone] += blend * (share * total - weights[bone])


def triceps(s, p, weights):
    """Round the guard arm without filling the fold against the ribs."""
    for side, (arm, fore, _) in ARM.items():
        down, forward, outside, depth, lateral = arm_axes(p, s, side)
        total = weights[arm] + weights[BICEP[side]] + weights[fore] + weights[TWIST[side]]
        band = ramp(.19, .84, total) * ramp(14., 30., p[:, 0] * side)
        cap = bell(down, 17.8, 12.5) * ramp(4., 15., down) * ramp(38., 28., down)
        high = cap * ramp(1., 10., lateral) * (1.68 if side > 0 else .04)
        # Keep the lower, inside edge on the arm. Expanding the soft
        # armpit as well would pinch it on a two-handed downswing.
        inside = ramp(6., -.5, lateral) * ramp(.56, .855, total) * ramp(-7.5, -2., lateral)
        crook = inside * bell(down, 23.2, 6.55) * ramp(11., 18., down) * ramp(33., 26., down)
        low = crook * (2.15 if side > 0 else -.09) * (1. - .97 * ramp(-2., 6., depth))
        elbow = bell(down, 34.4, 7.1) * ramp(24., 34., down) * ramp(49., 40., down)
        p += np.outer(band * (high - low + elbow * (.85 if side > 0 else -.145)), outside)
        roundness = .32 * ramp(-1., -9., depth) - .56 * ramp(0., 9., depth)
        p += np.outer(band * (cap * roundness - .44 * crook), forward)


def footing(s, p):
    """Widen the inside of the calf and offset the two ankle bones in height."""
    x, y, z = p.T.copy()
    for side, chain in LEG.items():
        h, k, a = [s.to[j] for j in chain]
        center = h[:2] + np.outer(ramp(h[2], k[2], z), k[:2] - h[:2])
        center += np.outer(ramp(k[2], a[2], z), a[:2] - k[:2])
        lateral = (x - center[:, 0]) * side
        front = y - center[:, 1]
        part = ramp(1., 5., side * x) * ramp(121., 109., z) * ramp(6., 15., z)
        calf = bell(z, 52., 12.)
        low = bell(z, 20., 16.)
        inner = ramp(0., -6., lateral)
        outer = ramp(.4, 7., lateral)
        bone = .28 * bell(z, 13.6, 2.9) * inner + .31 * bell(z, 11.8, 2.8) * outer
        width = (outer - inner) * (.90 * low + bone) + (.18 * outer - .61 * inner) * calf
        p[:, 0] += side * part * (width - .58 * inner * bell(z, 89., 13.))
        p[:, 1] += part * np.tanh(front / 4.) * (.56 * low + .15 * calf - .22 * bell(z, 93., 16.))


def relief(p, faces, dye):
    """Continue the rib cage into the flank and carry the chest up with the arm."""
    x, y, z = p.T.copy()
    a = abs(x)
    front = ramp(6.5, 13., y) * ramp(21., 13., a)
    # Broader planes and shallower shadows on both sides of the linea alba.
    covered = ramp(133., 152., z) * ramp(202., 192., z) * front
    navel = bell(z, 150., 1.8) * bell(x, 0., 1.44)
    curve = p.copy()
    fair(curve, faces, .63 * covered * (1. - .85 * navel), 3.4)
    p[:, 1] = curve[:, 1]
    color = .52 + .24 * bell(x, 0., 3.) + .08 * bell(z, 155., 9.)
    dye += (covered * color * (1. - .79 * navel))[:, None] * (np.array([.623, .242, .110]) - dye)
    chest = bell(z, 181., 12.) * bell(a, 0., 1.94)
    abdomen = bell(z, 159., 10.) * bell(a, 0., 1.54)
    p[:, 1] += front * (.69 * chest + .59 * abdomen + .51 * bell(z, 154., 10.) * bell(a, 9.5, 3.1))
    p[:, 2] += front * 2.05 * bell(z, 172., 12.2) * bell(a, 11., 11.)
    # Raise the axillary fold toward the deltoid. Fade out under the scapula.
    hem = bell(a, 24., 12.5) * bell(z, 171., 16.5) * bell(y, 3., 17.)
    lat = bell(a, 22., 11.) * bell(z, 166., 13.) * bell(y, 2., 16.)
    flank = bell(a, 18., 6.) * bell(z, 146., 9.4)
    rib = ramp(6., 14., a) * ramp(33., 22., a) * ramp(126., 145., z)
    cap = ramp(9., 19., a) * ramp(39., 28., a)
    lift = rib * ramp(-9., -.7, y)
    p[:, 0] += np.sign(x) * rib * (-2.79 * lat * (.74 + .26 * lift) + .69 * flank)
    p[:, 2] += 3.39 * hem * lift + cap * 2.37 * bell(a, 21., 12.) * bell(z, 199., 7.4) * bell(y, 6., 14.)


def front_plane(p, t, dye):
    """Shape the lower pectoral border and let the abdomen widen into the ribs."""
    x, y, z = p.T.copy()
    a = abs(x)
    chest = ramp(8., 15., y) * ramp(21., 14., a) * ramp(163., 177., z) * ramp(201., 191., z)
    # Smooth the center while preserving the shallow channel over the sternum.
    mid = chest * bell(x, 0., 6.)
    curve = p.copy()
    fair(curve, t, .75 * mid, 3.55)
    p[:, 1] += curve[:, 1] - p[:, 1]
    settle = .49 * bell(x, -3.8, 3.2) - .47 * bell(x, 2.1, 2.)
    slope = .39 * bell(a, 8.3, 5.1) - .35 * bell(x, 0., 1.8)
    edge = 174.6 + .032 * (a - 9.) ** 2
    shelf = .50 * bell(z, edge + 4., 4.2) - .58 * bell(z, edge, 1.65)
    p[:, 1] += chest * (settle + slope * bell(z, 184., 9.) + shelf * ramp(1., 7., a))
    # Flatten the hard shadow at the medial edge of the chest.
    tint = mid * (.60 + .25 * bell(x, 0., 1.7))
    dye += tint[:, None] * (np.array([.639, .247, .111]) - dye)
    # The paired rectus bellies are broad near the rib margin. Keep the
    # tendinous intersections visible in the side light.
    abdomen = ramp(6., 12., y) * ramp(16., 10., a) * ramp(146., 153., z) * ramp(176., 168., z)
    line = 1. - .62 * bell(z, 151., 1.7)
    belly = bell(a, 4.8, 4.25)
    tendon = bell(z, 165.6 - .19 * a, 1.32) + .84 * bell(z, 157.3 - .15 * a, 1.36)
    fold = bell(z, 170., 3.) + bell(z, 161., 3.7) + .82 * bell(z, 154., 3.)
    p[:, 1] += abdomen * (belly * (.33 * fold - .26 * tendon) - .12 * line * bell(a, 0., 1.5))
    dye *= 1. + (abdomen * (.034 * fold - .053 * tendon) * belly)[:, None]
    # Two small warm painted accents above the lower border, with a soft rim.
    r = ((a - 13.5) / 1.25) ** 2 + ((z - 178.9 - .17 * np.sign(x)) / 1.1) ** 2
    stamp = chest * np.exp(-r)
    p[:, 1] += stamp * .22
    dye += stamp[:, None] * (np.array([.464, .114, .067]) - dye)


def taper(s, p, weights):
    """Continue the high belly below both elbows to the tendons at the wrist."""
    for side, (upper, fore, _) in ARM.items():
        wrist = TWIST[side]
        delta = p - s.to[fore]
        direction = norm(s.to[wrist] - s.to[fore])
        along = delta @ direction
        radial = delta - np.outer(along, direction)
        radius = np.linalg.norm(radial, axis=1)
        # Round the shoulder of each section without losing the two tendons.
        arm = weights[upper] + weights[BICEP[side]] + weights[fore] + weights[wrist]
        influence = ramp(.30, .92, arm) * ramp(-3.4, 4.8, along) * ramp(28.2, 23.6, along)
        target = 6.93 - .0065 * (along - 5.7) ** 2
        ease = (.47 + .11 * bell(along, 6., 6.)) * (target - radius)
        shape = -.22 * bell(along, 6.2, 4.9) + .25 * bell(along, 21., 5.5)
        p += (influence * (ease + shape))[:, None] * road.unit(radial)


def finish(opened, p, faces, weights, dye, portion):
    """Paint the open form before binding the raised shoulders and bent legs."""
    s = opened.s
    p = shoulders(s, p, faces, weights)
    p = mass(s, p, faces, weights)
    p, light = ribcage(p, faces, weights)
    light *= contours(p, weights)
    light *= breadth(s, p, weights)
    p = folds(p, faces, weights)
    p, shade = back_and_sides(p, faces, weights)
    at, normal = opened.rest(p, road.normals(p, faces), weights)
    dye += tint(at, normal) * (1. - portion[:, None])
    dye *= (light * shade)[:, None]
    bind(s, p, faces, weights)
    p, first = panels(p, faces, weights)
    p, second = blades(p, faces)
    dye *= (first * second)[:, None]
    p = chest(p, faces, dye)
    p = ribs(p, faces, weights, dye)
    girdle(s, p, faces, weights)
    p = collarbones(p, faces, dye)
    p = proportions(s, p, faces, weights, dye)
    upper_arms(s, p, faces, weights)
    lower_leg(s, p)
    deltoids(s, p, weights)
    triceps(s, p, weights)
    footing(s, p)
    relief(p, faces, dye)
    front_plane(p, faces, dye)
    return p, dye
